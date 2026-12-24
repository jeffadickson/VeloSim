// A static counter must be shared within a model and isolated across
// instances. An automatic row is fresh even after out-of-range writes.
#include "Vt.h"
#include <array>
#include <cstdint>
#include <cstdlib>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    VerilatedContext first, second;
    Vt a(&first), b(&second);
    uint32_t calls[2]{};
    for (size_t i = 0; i + 1 < size && i < 128; i += 2) {
        const auto which = data[i] >> 7;
        Vt& model = which ? b : a;
        const int key = (data[i] & 7) - 2;
        model.clk = 0;
        model.idx = static_cast<uint32_t>(key);
        model.payload = data[i + 1];
        model.eval();
        model.clk = 1;
        model.eval();
        std::array<uint32_t, 4> expected{};
        const uint32_t value = data[i + 1] + ++calls[which];
        if (key >= 0 && key < 4) expected[key] = value;
        if (std::array<uint32_t, 4>{model.x0, model.x1, model.x2, model.x3} != expected)
            std::abort();
    }
    a.final();
    b.final();
    return 0;
}
