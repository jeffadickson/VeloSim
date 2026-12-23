// An array of rows is the independent reference for flattened access.
// Each input encodes up to 42 clock edges. Invalid writes retain all rows.
#include "Vt.h"
#include <array>
#include <cstdint>
#include <cstdlib>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    VerilatedContext ctx;
    Vt model(&ctx);
    std::array<std::array<uint32_t, 5>, 3> rows{};
    for (size_t i = 0; i + 2 < size && i < 126; i += 3) {
        const int row = (data[i] & 7) - 4;
        const int col = (data[i + 1] & 15) - 8;
        const uint32_t value = data[i + 2];
        model.clk = 0;
        model.r = static_cast<uint32_t>(row);
        model.c = static_cast<uint32_t>(col);
        model.v = value;
        model.eval();
        model.clk = 1;
        model.eval();
        const bool valid = -1 <= row && row <= 1 && -2 <= col && col <= 2;
        if (valid) rows[row + 1][col + 2] = value;
        if (model.selected != (valid ? value : 0u) ||
            model.lo != rows[0][4] || model.hi != rows[1][0])
            std::abort();
    }
    model.final();
    return 0;
}
