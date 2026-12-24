// Drive up to 64 activations per input. Repeated keys must not
// preserve entries or overwrite the next activation's default.
#include "Vt.h"
#include <cstdint>
#include <cstdlib>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    VerilatedContext ctx;
    Vt model(&ctx);
    for (size_t i = 0; i + 1 < size && i < 128; i += 2) {
        const uint32_t key = static_cast<uint32_t>(static_cast<int>(data[i]) - 128);
        const uint32_t value = data[i + 1];
        model.clk = 0;
        model.k = key;
        model.v = value;
        model.eval();
        model.clk = 1;
        model.eval();
        if (model.before_size != 0 || model.current != value || model.missing != key)
            std::abort();
    }
    model.final();
    return 0;
}
