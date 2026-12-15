// Independent two-state memory loading checks. Run in the CTest build tree.
#include "velosim_verilated.hpp"
#include <random>

int main() {
    const char* path = "readmem-runtime-fixture.mem";
    std::vector<uint64_t> got;
    auto read = [&](const std::string& contents, bool hex = false) {
        got.clear();
        std::ofstream(path, std::ios::binary) << contents;
        return vsim_rt::sv_readmem(path, hex, 6, 2, 14, false, 0, false, 0,
            [&](int64_t offset, const auto& words) {
                if (offset != static_cast<int64_t>(got.size())) std::abort();
                got.push_back(words.at(0));
            });
    };
    if (!read("# header\r\n010/*gap*/011// tail\n@0_4 1_x_z\n") ||
        got != std::vector<uint64_t>{2,3,4}) return 1;
    for (auto bad : {"a0", "2", "@", "@2x 1", "@fffffffffffffffff 0",
                     "@10 1", "@1 0", "/*", "00Q", "_", "1 / 0"}) {
        if (read(bad)) return 2;
    }
    // A six-bit element retains the low bits of each hexadecimal word.
    std::mt19937 rng(126);
    for (int i = 0; i < 256; ++i) {
        const auto word = rng();
        std::ostringstream text;
        text << std::hex << word;
        if (!read(text.str(), true) || got != std::vector<uint64_t>{word & 63}) return 3;
    }
    return std::remove(path) != 0;
}
