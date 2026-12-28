// See object_store.hpp.
#include "object_store.hpp"

#include "sha256.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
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

ObjectStore::ObjectStore(fs::path folder, uintmax_t limit) : folder_(std::move(folder)), limit_(limit) {}

bool ObjectStore::fetch(const std::string& key, const fs::path& to) const noexcept {
    if (!limit_) return false;
    try {
        const fs::path from = entry(key);
        const std::optional<std::string> text = read(from);
        if (!text) return false;
        std::error_code ignored;
        const size_t end = text->find('\n');
        const std::string_view object = end == text->npos ? std::string_view{} : std::string_view(*text).substr(end + 1);
        if (object.empty() || text->compare(0, end + 1, head(key, object)) != 0) {
            fs::remove(from, ignored);
            return false;
        }
        if (!write(to, object, {})) return false;
        fs::last_write_time(from, fs::file_time_type::clock::now(), ignored);  // In use
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

void ObjectStore::store(const std::string& key, const fs::path& from) const noexcept {
    if (!limit_) return;
    fs::path part;
    std::error_code ignored;
    try {
        const std::optional<std::string> object = read(from);
        if (!object || object->empty()) return;
        const fs::path to = entry(key);
        fs::create_directories(to.parent_path());
        part = temporary(to);
        if (write(part, head(key, *object), *object)) fs::rename(part, to);  // Replaces an entry that another build made.
    } catch (const std::exception&) {
    }
    if (!part.empty()) fs::remove(part, ignored);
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
