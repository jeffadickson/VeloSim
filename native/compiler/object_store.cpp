// See object_store.hpp.
#include "object_store.hpp"

#include "sha256.hpp"
#include "velosim_log.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <optional>
#include <random>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace velosim::compiler {
namespace {

namespace fs = std::filesystem;

std::optional<std::string> read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    std::ostringstream text;
    text << in.rdbuf();
    if (in.bad()) return {};  // An empty file only sets `text` to failed.
    return std::move(text).str();
}

bool write(const fs::path& path, std::string_view first, std::string_view second) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << first << second;
    out.close();
    return static_cast<bool>(out);
}

// The first line of an entry. The digest covers the key too, so an entry under a wrong name isn't taken.
std::string head(const std::string& key, std::string_view object) {
    Sha256 digest;
    digest.add(key);
    digest.add(object);
    return "velosim object 1 " + digest.hex() + "\n";
}

fs::path temporary(const fs::path& path) {
    static const unsigned long long self = (static_cast<unsigned long long>(std::random_device{}()) << 32) | std::random_device{}();
    static std::atomic<unsigned> count{0};
    return path.string() + "." + std::to_string(self) + "-" + std::to_string(count++) + ".tmp";
}

} // namespace

fs::path cache_root() {
    const auto environment = [](const char* name) {
        const char* value = std::getenv(name);
        return std::string(value ? value : "");
    };
    if (const std::string set = environment("VELOSIM_CACHE"); !set.empty()) return set;
#if defined(_WIN32)
    if (const std::string local = environment("LOCALAPPDATA"); !local.empty()) return fs::path(local) / "velosim" / "cache";
#else
    if (const std::string cache = environment("XDG_CACHE_HOME"); !cache.empty()) return fs::path(cache) / "velosim";
    if (const std::string home = environment("HOME"); !home.empty()) return fs::path(home) / ".cache" / "velosim";
#endif
    throw std::runtime_error("no folder for the cache, set VELOSIM_CACHE");
}

ObjectStore::ObjectStore(fs::path folder, uintmax_t limit) : folder_(std::move(folder)), limit_(limit) {}

ObjectStore ObjectStore::of_user() {
    uintmax_t limit = uintmax_t{5} << 30;
    if (const char* set = std::getenv("VELOSIM_CACHE_SIZE"); set && *set) {
        try {
            limit = parse_size(set);
        } catch (const std::invalid_argument&) {
            vsim_log::say(vsim_log::Level::warning) << "velosim: VELOSIM_CACHE_SIZE isn't a size such as 500M or 5G, using 5G\n";
        }
    }
    try {
        return ObjectStore(cache_root() / "objects", limit);
    } catch (const std::runtime_error&) {
        return {};
    }
}

std::optional<std::string> ObjectStore::get(const std::string& key) const noexcept {
    if (!limit_) return {};
    try {
        const fs::path from = entry(key);
        std::optional<std::string> text = read(from);
        if (!text) return {};
        std::error_code ignored;
        const size_t end = text->find('\n');
        const std::string_view object = end == text->npos ? std::string_view{} : std::string_view(*text).substr(end + 1);
        if (object.empty() || text->compare(0, end + 1, head(key, object)) != 0) {
            fs::remove(from, ignored);
            return {};
        }
        fs::last_write_time(from, fs::file_time_type::clock::now(), ignored);  // In use
        text->erase(0, end + 1);
        return text;
    } catch (const std::exception&) {
        return {};
    }
}

void ObjectStore::put(const std::string& key, std::string_view object) const noexcept {
    if (!limit_ || object.empty()) return;
    fs::path part;
    std::error_code ignored;
    try {
        const fs::path to = entry(key);
        fs::create_directories(to.parent_path());
        part = temporary(to);
        if (write(part, head(key, object), object)) fs::rename(part, to);  // Replaces an entry that another build made.
    } catch (const std::exception&) {
    }
    if (!part.empty()) fs::remove(part, ignored);
}

bool ObjectStore::fetch(const std::string& key, const fs::path& to) const noexcept {
    const std::optional<std::string> object = get(key);
    return object && write(to, *object, {});
}

void ObjectStore::store(const std::string& key, const fs::path& from) const noexcept {
    if (!limit_) return;
    if (const std::optional<std::string> object = read(from)) put(key, *object);
}

void ObjectStore::trim(uintmax_t stored) const noexcept {
    if (!limit_) return;
    try {
        std::error_code ec;
        const auto now = fs::file_time_type::clock::now();
        const fs::path mark = folder_ / "trimmed";
        const auto last = fs::last_write_time(mark, ec);
        if (!ec && now - last < std::chrono::minutes(10) && stored < limit_ / 10) return;
        if (!fs::is_directory(folder_, ec)) return;
        write(mark, "", "");

        struct Entry {
            fs::path path;
            uintmax_t size;
            fs::file_time_type used;
        };
        std::vector<Entry> entries;
        uintmax_t total = 0;
        for (const auto& group : fs::directory_iterator(folder_)) {
            if (!group.is_directory(ec)) continue;
            for (auto it = fs::directory_iterator(group.path(), ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
                std::error_code gone;  // Another build may remove it meanwhile.
                Entry e{it->path(), it->file_size(gone), {}};
                if (!gone) e.used = it->last_write_time(gone);
                if (gone) continue;
                if (e.path.extension() == ".tmp") {
                    if (now - e.used > std::chrono::hours(24)) fs::remove(e.path, gone);  // Left by a build that was stopped
                    continue;
                }
                total += e.size;
                entries.push_back(std::move(e));
            }
        }
        if (total <= limit_) return;
        std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) { return a.used < b.used; });
        // Somewhat more than needed, so that not every build has to do this.
        for (const Entry& e : entries) {
            if (total <= limit_ - limit_ / 10) break;
            if (fs::remove(e.path, ec)) total -= e.size;
        }
    } catch (const std::exception&) {
    }
}

uintmax_t ObjectStore::parse_size(const std::string& text) {
    size_t end = 0;
    while (end < text.size() && text[end] >= '0' && text[end] <= '9') ++end;
    const std::string unit = text.substr(end);
    const int shift = unit.empty() || unit == "M" || unit == "m" ? 20 : unit == "G" || unit == "g" ? 30 : unit == "K" || unit == "k" ? 10 : 0;
    if (!end || end > 9 || !shift) throw std::invalid_argument("not a size: " + text);
    return std::stoull(text.substr(0, end)) << shift;
}

} // namespace velosim::compiler
