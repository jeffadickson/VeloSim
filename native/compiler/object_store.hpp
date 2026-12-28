// Compiled objects shared by all builds of a user. See docs/model-build-time.md.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace velosim::compiler {

/// The folder for everything that later builds can use again: VELOSIM_CACHE, or the usual place of the system. Throws
/// std::runtime_error if there is none.
std::filesystem::path cache_root();

/// A folder of compiled objects and generated models, each under the key of everything it was made from. Several programs can use it at once: an entry
/// appears complete or not at all, and it is checked before use. Trouble with the folder is never an error, only a miss.
class ObjectStore {
public:
    ObjectStore() = default;  // Finds and keeps nothing.
    /// Keeps about `limit` bytes. 0: finds and keeps nothing.
    ObjectStore(std::filesystem::path folder, uintmax_t limit);

    /// The store in the cache folder, with the limit of VELOSIM_CACHE_SIZE. Without such a folder it keeps nothing.
    static ObjectStore of_user();

    explicit operator bool() const { return limit_ != 0; }
    /// The entry with this key, if there is one. Removes a damaged one.
    std::optional<std::string> get(const std::string& key) const noexcept;
    void put(const std::string& key, std::string_view object) const noexcept;
    /// Writes the object with this key to `to`. False if there is none.
    bool fetch(const std::string& key, const std::filesystem::path& to) const noexcept;
    /// Keeps a copy of the object `from`.
    void store(const std::string& key, const std::filesystem::path& from) const noexcept;
    /// Removes the entries that were unused for longest when the folder is over its limit. Looks at most every ten
    /// minutes, or at once after `stored` bytes that are much for the limit.
    void trim(uintmax_t stored) const noexcept;

    /// "500M", "5G" or a plain number of megabytes. Throws std::invalid_argument for anything else.
    static uintmax_t parse_size(const std::string& text);

private:
    std::filesystem::path folder_;
    uintmax_t limit_ = 0;

    std::filesystem::path entry(const std::string& key) const { return folder_ / key.substr(0, 2) / (key.substr(2) + ".obj"); }
};

} // namespace velosim::compiler
