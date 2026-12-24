#include "Vtop.h"
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>

// Use the same opaque edge driver in each simulator.
[[gnu::noinline]] static void tick(Vtop& m) {
    m.clk = 0;
    m.eval();
    m.clk = 1;
    m.eval();
}

int main() {
    Vtop m;
    std::array<uint32_t, 256> ram{};
    m.reset = 1;
    m.we = 1;
    m.ra = 0;
    // Initialize every address explicitly before the timed interval.
    for (unsigned i = 0; i < ram.size(); ++i) {
        m.wa = i;
        m.data = ram[i] = i * 0x9e3779b9u;
        tick(m);
    }
    if (m.rd || m.product || m.state) return 1;
    m.reset = 0;
    uint32_t rd = 0, product = 0, state = 0, seed = 0x56a10u;
    constexpr unsigned cycles = 2000000;
    const auto start = std::chrono::steady_clock::now();
    for (unsigned i = 0; i < cycles; ++i) {
        seed = seed * 1664525u + 1013904223u;
        const unsigned wa = seed >> 24;
        const unsigned ra = i % 8 == 0 ? wa : (seed >> 8) & 255u;
        const bool write = i % 4 != 3;
        m.wa = wa;
        m.ra = ra;
        m.we = write;
        m.data = seed;
        tick(m);
        // Reverse stage order emulates simultaneous register updates.
        state += product;
        product = rd + (rd << 8);
        rd = ram[ra];
        if (write) ram[wa] = seed;
        if (m.rd != rd || m.product != product || m.state != state) {
            std::fprintf(stderr, "cycle=%u read=%08x/%08x product=%08x/%08x state=%08x/%08x\n",
                i, unsigned(m.rd), rd, unsigned(m.product), product, unsigned(m.state), state);
            return 1;
        }
    }
    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
    std::printf("%u,%08x,%.9f\n", cycles, state, elapsed.count());
    m.final();
}
