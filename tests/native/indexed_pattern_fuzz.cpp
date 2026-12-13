// Check a full-width rotation and the low byte of each rotated value.
// Inputs span positive and negative signed int representations.
#include "Vt.h"
#include <cstdint>
#include <cstdlib>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    VerilatedContext ctx;
    Vt model(&ctx);
    for (size_t i = 0; i + 2 < size && i < 126; i += 3) {
        const uint32_t x = data[i] * 0x01010101u;
        const uint32_t y = data[i + 1] * 0x01010101u;
        const uint32_t z = data[i + 2] * 0x01010101u;
        model.clk = 0;
        model.x = x;
        model.y = y;
        model.z = z;
        model.eval();
        model.clk = 1;
        model.eval();
        const uint32_t packed = (data[i + 1] << 16) | (data[i + 2] << 8) | data[i];
        if (model.first != y || model.middle != z || model.last != x ||
            model.packed_result != packed)
            std::abort();
    }
    model.final();
    return 0;
}
