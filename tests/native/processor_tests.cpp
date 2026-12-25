// The parts of the runtime that depend on the processor or the C++ library, against plain code.
#include "velosim_verilated.hpp"
#include "velosim_lv.hpp"
#include <cstdio>
#include <random>

int main() {
    std::mt19937_64 rng(1);
    alignas(16) unsigned char a[65], b[65];
    for (int round = 0; round < 20000; ++round) {
        // Few differences, many, or one in each position, at aligned and other addresses.
        const size_t shift = round & 1;
        for (size_t i = 0; i < 65; ++i) a[i] = b[i] = static_cast<unsigned char>(rng());
        const int changes = round < 128 ? 1 : static_cast<int>(rng() % 80);
        for (int c = 0; c < changes; ++c) {
            const size_t at = (round < 128 ? static_cast<size_t>(round / 2) : rng() % 64) + shift;
            b[at] ^= static_cast<unsigned char>(1u << (rng() % 8));
        }
        uint64_t expected = 0;
        for (size_t i = 0; i < 64; ++i) expected |= static_cast<uint64_t>(a[shift + i] != b[shift + i]) << i;
        if (vsim_rt::differing_bytes(a + shift, b + shift) != expected) {
            std::fprintf(stderr, "differing_bytes, round %d\n", round);
            return 1;
        }
    }
    for (int round = 0; round < 20000; ++round) {
        const uint64_t x = round ? rng() >> (rng() % 64) : ~0ULL, y = round ? rng() >> (rng() % 64) : ~0ULL;
        const uint64_t x0 = x & 0xffffffff, x1 = x >> 32, y0 = y & 0xffffffff, y1 = y >> 32;
        const uint64_t middle = x1 * y0 + (x0 * y0 >> 32), other = x0 * y1 + (middle & 0xffffffff);
        uint64_t hi = 0;
        const uint64_t lo = vsim_rt::lv_mul64(x, y, hi);
        if (lo != x * y || hi != x1 * y1 + (middle >> 32) + (other >> 32)) {
            std::fprintf(stderr, "lv_mul64, round %d\n", round);
            return 2;
        }
    }
    // Two roundings, one for each operator.
    volatile double tenth = 0.1, ten = 10.0;
    const double product = tenth, factor = ten;
    if (product * factor - 1.0 != 0.0) {
        std::fprintf(stderr, "a product and a difference were rounded once\n");
        return 3;
    }
    const std::pair<const char*, double> numbers[] = {{"1.5", 1.5}, {"-2.25e2x", -225.0}, {"3e", 3.0}, {"4e+", 4.0}, {".5", 0.5}, {"7.", 7.0},
        {"0.1", 0.1}, {"1e-3", 0.001}, {"1E3", 1000.0}, {"", 0.0}, {"-", 0.0}, {".", 0.0}, {"+1", 0.0}, {"x1", 0.0}, {"0x10", 0.0}, {"1e999", 0.0}};
    for (const auto& [text, value] : numbers) {
        if (vsim_rt::sv_parse_real(text) != value) {
            std::fprintf(stderr, "sv_parse_real of '%s'\n", text);
            return 4;
        }
    }
    std::puts("processor tests passed");
    return 0;
}
