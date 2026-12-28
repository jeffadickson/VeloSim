// Keeps what the generator made from a large design. See docs/model-build-time.md.
#pragma once

#include "object_store.hpp"
#include "velosim_log.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace velosim::compiler {

/// Finds the model that an earlier run of the same generator made from the same design with the same options.
class GeneratorCache {
public:
    /// What the generator reported on the way, with the ends of the lines
    using Messages = std::vector<std::pair<vsim_log::Level, std::string>>;
    struct Generated {
        Messages messages;
        std::string model;
    };
    /// Designs with smaller files are generated in a moment. They aren't worth the space, above all thousands of tests.
    static constexpr uintmax_t kSmallestDesign = uintmax_t{2} << 20;

    /// `args`: the design file, the output file and the options. With an option that isn't known to be covered by the key,
    /// nothing is found or kept.
    GeneratorCache(std::vector<std::string> args, ObjectStore store);

    /// Empty if there is no key.
    const std::string& key() const { return key_; }
    std::optional<Generated> find() const;
    /// Keeps the result, unless an input has changed since the constructor read it.
    void keep(const Generated& generated) const;

private:
    struct Input {
        std::filesystem::path path;
        uintmax_t size;
        std::filesystem::file_time_type time;
    };
    ObjectStore store_;
    std::vector<Input> inputs_;
    std::string key_;
};

} // namespace velosim::compiler
