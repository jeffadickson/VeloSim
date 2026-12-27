// Notes which cells of settled logic run in the same steps, for models made with --learn-groups.
#pragma once

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "velosim_files.hpp"
#include "velosim_log.hpp"

namespace vsim_rt {

// Keeps a sample of up to 256 steps, spread over the whole run however long it is. At its end it writes a text file, to
// the path in VELOSIM_GROUPS or else to velosim.groups:
//
//     velosim-groups 1
//     module MODULE<tab>INSTANCE
//     64 hexadecimal digits, one bit for each step<space>SIGNAL
//     ...
//     end CHECKSUM
//
// Such lines are grouped by instance. A line "off" at the top says that groups learned from this design were not faster.
class GroupSample {
public:
    GroupSample(const char* const* names, size_t cells) : names_(names), ran_(cells) {}
    GroupSample(const GroupSample&) = delete;
    GroupSample& operator=(const GroupSample&) = delete;
    ~GroupSample() {
        if (used_) write();
    }

    // A new step
    void step() {
        slot_ = Steps;
        if (++steps_ == next_) take();
    }
    // A cell runs
    void ran(size_t cell) {
        if (slot_ < Steps) ran_[cell][slot_ / 64] |= uint64_t{1} << (slot_ % 64);
    }

private:
    static constexpr size_t Steps = 256;
    const char* const* names_;
    std::vector<std::array<uint64_t, Steps / 64>> ran_;
    uint64_t steps_ = 0, next_ = 16, apart_ = 1, state_ = 1; // At the very start everything runs
    size_t used_ = 0, slot_ = Steps;

    void take() {
        if (used_ == Steps) { // Every other one stays
            for (auto& bits : ran_) {
                std::array<uint64_t, Steps / 64> kept{};
                for (size_t n = 0; n < Steps / 2; ++n) kept[n / 64] |= (bits[2 * n / 64] >> (2 * n % 64) & 1) << (n % 64);
                bits = kept;
            }
            used_ /= 2;
            apart_ *= 2;
        }
        slot_ = used_++;
        // At uneven distances, because the steps of a clock cycle repeat
        state_ = state_ * 6364136223846793005ULL + 1442695040888963407ULL;
        next_ = steps_ + 1 + (state_ >> 33) % (2 * apart_ - 1);
    }

    void write() const {
        std::map<std::string, std::string> instances; // Lines of each module and instance
        for (size_t cell = 0; cell < ran_.size(); ++cell) {
            std::array<char, 65> digits{};
            for (size_t n = 0; n < Steps / 64; ++n) std::snprintf(digits.data() + 16 * n, 17, "%016llx", static_cast<unsigned long long>(ran_[cell][n]));
            for (std::string_view rest = names_[cell]; !rest.empty();) {
                const std::string_view line = rest.substr(0, rest.find('\n'));
                rest.remove_prefix(line.size() + 1);
                const size_t tab = line.rfind('\t');
                instances[std::string(line.substr(0, tab))] += std::string(digits.data()) + " " + std::string(line.substr(tab + 1)) + "\n";
            }
        }
        std::string text = "velosim-groups 1\n";
        for (const auto& [instance, lines] : instances) text += "module " + instance + "\n" + lines;
        uint64_t sum = 14695981039346656037ULL;
        for (const char c : text) sum = (sum ^ static_cast<unsigned char>(c)) * 1099511628211ULL;
        std::array<char, 32> end{};
        std::snprintf(end.data(), end.size(), "end %016llx\n", static_cast<unsigned long long>(sum));
        text += end.data();
        const char* const name = std::getenv("VELOSIM_GROUPS");
        const std::string path = name && *name ? name : "velosim.groups";
        // Under another name first, so that a run that is stopped leaves no half of a file
        const std::string part = path + ".part";
        const vsim_log::Failure failure{vsim_log::Level::error, "velosim: can't write " + path + "\n"};
        vsim_log::report(vsim_log::write_file(part, text, failure)
            .tap_error([&](const auto&) { std::remove(part.c_str()); })
            .bind([&](const auto&) {
                std::remove(path.c_str()); // Windows doesn't rename over a file
                return std::rename(part.c_str(), path.c_str()) == 0 ? vsim_log::done() : vsim_log::Done::err(failure);
            }));
    }
};

} // namespace vsim_rt
