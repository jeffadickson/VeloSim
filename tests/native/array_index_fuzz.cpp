// VSIM-M10-QUAL-032. One pair of bytes per edge, up to 64 edges.
// Keep independent running sums. A repeated map key replaces its old
// contribution, whereas the queue always grows. Use modulo-32 arithmetic.
#include "Vt.h"
#include <array>
#include <cstdint>
#include <cstdlib>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    VerilatedContext ctx;
    Vt model(&ctx);
    std::array<uint32_t, 256> previous{};
    uint32_t queue = 0, map = 0;
    for (size_t i = 0; i + 1 < size && i < 128; i += 2) {
        const uint8_t slot = data[i];
        const auto key = static_cast<uint32_t>(static_cast<int>(slot) - 128);
        const uint32_t value = data[i + 1];
        queue += static_cast<uint32_t>(i / 2) * value;
        map += key * (value - previous[slot]);
        previous[slot] = value;
        model.clk = 0;
        model.k = key;
        model.v = value;
        model.eval();
        model.clk = 1;
        model.eval();
        if (model.qsum != queue || model.msum != map) std::abort();
    }
    model.final();
    return 0;
}
