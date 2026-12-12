#include "Vtop.h"
#include <bit>
#include <chrono>
#include <cstdint>
#include <cstdio>

// Keep the header-only recurrence opaque to the driver and its oracle.
[[gnu::noinline]] void evaluate(Vtop& model) { model.eval(); }

// Both simulators use the same driver. Check every sampled output so the
// timing includes identical observation work and never credits a stale model.
int main() {
    Vtop top;
    top.clk = 0;
    top.reset = 1;
    top.data = 0;
    evaluate(top);
    top.clk = 1;
    evaluate(top);
    uint32_t expected = 0x13579bdfu;
    if (static_cast<uint32_t>(top.state) != expected) return 1;
    top.reset = 0;
    constexpr unsigned cycles = 2000000;
    const auto start = std::chrono::steady_clock::now();
    for (unsigned i = 0; i < cycles; ++i) {
        const uint32_t data = i * 1664525u + 1013904223u;
        top.data = data;
        top.clk = 0;
        evaluate(top);
        top.clk = 1;
        evaluate(top);
        expected = std::rotl(expected, 7) ^ (data + 0x9e3779b9u);
        if (static_cast<uint32_t>(top.state) != expected) {
            std::fprintf(stderr, "Mismatch at cycle %u\n", i);
            return 1;
        }
    }
    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
    std::printf("%u,%08x,%.9f\n", cycles, expected, elapsed.count());
    top.final();
}
