// QUAL-154. Each five-byte action selects an instance, a mode and
// a full-width int request. Failed calls must leave both objects intact.
#include "Vt.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* bytes, size_t size) {
    VerilatedContext ctx;
    Vt model(&ctx);
    std::array<uint32_t, 2> expected{};
    for (size_t pos = 0; pos + 4 < size && pos < 160; pos += 5) {
        const auto control = bytes[pos];
        const unsigned index = control & 1;
        const bool freeze = control & 2;
        const bool own = control & 4;
        uint32_t request = 0;
        for (unsigned i = 0; i < 4; ++i)
            request |= uint32_t(bytes[pos + 1 + i]) << (i * 8);
        // Exercise both the narrow feasible interval and arbitrary bits.
        if (control & 8) request &= 31;
        const uint32_t pin = own ? 17 : request;
        const bool feasible = pin <= 31 && (!freeze || expected[index] == pin);
        if (feasible) expected[index] = pin;

        model.clk = 0;
        model.which = index;
        model.freeze = freeze;
        model.use_own = own;
        model.request = request;
        model.eval();
        model.clk = 1;
        model.eval();
        if (model.result != uint32_t(feasible) || model.value_a != expected[0] ||
            model.value_b != expected[1]) std::abort();
    }
    model.final();
    return 0;
}
