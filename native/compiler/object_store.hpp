// Compiled objects shared by all builds of a user. See docs/model-build-time.md.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace velosim::compiler {

/// A folder of objects, each under the key of everything it was made from. Several programs can use it at once: an entry
/// appears complete or not at all, and it is checked before use. Trouble with the folder is never an error, only a miss.
class ObjectStore {
public:
    ObjectStore() = default;  // Finds and keeps nothing.
    /// Keeps about `limit` bytes. 0: finds and keeps nothing.
    ObjectStore(std::filesystem::path folder, uintmax_t limit);

    explicit operator bool() const { return limit_ != 0; }
    /// Writes the object with this key to `to`. False if there is none. Removes a damaged one.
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
