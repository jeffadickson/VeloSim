// See generator_cache.hpp.
#include "generator_cache.hpp"

#include "sha256.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <string_view>
#include <vector>

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace velosim::compiler {
namespace {

namespace fs = std::filesystem;

// An option belongs here only if the model depends on nothing but the design, the option, its value and the content of
// the file it names, and if it writes no other file.
constexpr std::string_view kPlain[] = {"--public-flat-rw", "--four-state", "--trace", "--no-timing", "--no-fold-wires", "--skip-clocked", "--learn-groups",
                                       "--no-assert-case", "--assert-case", "--no-assert", "--no-stop-fail", "--autoflush", "--settle-reads",
                                       "--early-disable-iff", "--self-driven", "--x-initial-edge", "--public-params", "--public-ignore", "--savable",
                                       "--save-state", "--root-access"};
constexpr std::string_view kWithValue[] = {"--timescale", "--timescale-override", "--share-code", "--random-groups", "--x-assign", "--x-initial", "--vpi",
                                           "--public-depth", "--model-name"};
constexpr std::string_view kWithInput[] = {"--groups", "--metacomments", "--vpi-rules"};

template <size_t N> bool in(const std::string_view (&list)[N], std::string_view word) { return std::find(list, list + N, word) != list + N; }

fs::path own_program() {
#if defined(_WIN32)
    std::wstring name(32768, L'\0');
    name.resize(GetModuleFileNameW(nullptr, name.data(), static_cast<DWORD>(name.size())));
    return name;
#elif defined(__APPLE__)
    std::string name(4096, '\0');
    auto size = static_cast<uint32_t>(name.size());
    return _NSGetExecutablePath(name.data(), &size) == 0 ? fs::path(name.c_str()) : fs::path();
#else
    return "/proc/self/exe";
#endif
}

// The digest of a file. Empty if it can't be read.
std::string digest(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    Sha256 out;
    std::vector<char> part(1 << 20);
    while (in.read(part.data(), static_cast<std::streamsize>(part.size())), in.gcount() > 0)
        out.bytes({part.data(), static_cast<size_t>(in.gcount())});
    return in.bad() ? std::string() : out.hex();
}

} // namespace

GeneratorCache::GeneratorCache(std::vector<std::string> args, ObjectStore store) : store_(std::move(store)) {
    std::error_code ec;
    if (!store_ || args.size() < 2) return;
    const uintmax_t size = fs::file_size(args[0], ec);
    if (ec || size < kSmallestDesign) return;
    std::vector<fs::path> files{args[0]};
    Sha256 key;
    key.add("velosim model 1");
    for (size_t i = 2; i < args.size(); ++i) {
        key.add(args[i]);
        if (in(kPlain, args[i])) continue;
        const bool input = in(kWithInput, args[i]);
        if ((!input && !in(kWithValue, args[i])) || i + 1 == args.size()) return;
        key.add(args[++i]);
        if (input) files.emplace_back(args[i]);
    }
    files.push_back(own_program());
    for (const fs::path& file : files) {
        Input input{file, fs::file_size(file, ec), {}};
        if (!ec) input.time = fs::last_write_time(file, ec);
        const std::string text = ec || !input.size ? std::string() : digest(file);
        if (text.empty()) return;  // Missing or empty. The generator says so each time.
        key.add(text);
        inputs_.push_back(std::move(input));
    }
    key_ = key.hex();
}

// An entry is the number of messages, then for each its level, its length and its text, and then the model.
std::optional<GeneratorCache::Generated> GeneratorCache::find() const {
    if (key_.empty()) return {};
    std::optional<std::string> text = store_.get(key_);
    if (!text) return {};
    size_t at = 0;
    const auto number = [&]() -> std::optional<size_t> {
        size_t value = 0;
        const auto [end, error] = std::from_chars(text->data() + at, text->data() + text->size(), value);
        if (error != std::errc{} || end == text->data() + text->size() || *end != '\n') return {};
        at = static_cast<size_t>(end - text->data()) + 1;
        return value;
    };
    Generated out;
    const auto count = number();
    if (!count) return {};
    for (size_t i = 0; i < *count; ++i) {
        const auto level = number(), size = number();
        if (!level || !size || *size > text->size() - at) return {};
        out.messages.emplace_back(static_cast<vsim_log::Level>(*level), text->substr(at, *size));
        at += *size;
    }
    text->erase(0, at);
    out.model = std::move(*text);
    return out;
}

void GeneratorCache::keep(const Generated& generated) const {
    if (key_.empty() || generated.model.empty()) return;
    for (const Input& input : inputs_) {
        std::error_code ec;
        if (fs::file_size(input.path, ec) != input.size || ec || fs::last_write_time(input.path, ec) != input.time || ec) return;
    }
    std::string text = std::to_string(generated.messages.size()) + "\n";
    for (const auto& [level, message] : generated.messages)
        text += std::to_string(static_cast<int>(level)) + "\n" + std::to_string(message.size()) + "\n" + message;
    text += generated.model;
    store_.put(key_, text);
    store_.trim(text.size());
}

} // namespace velosim::compiler
