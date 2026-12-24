// VSIM-M10-QUAL-005. Each enabled bit must invert the subsequent blocking
// value. Inspect the output at the host boundary before the finish slot.
#include "Vtop.h"
#include <cstdio>

int main() {
    for (unsigned mask = 0; mask < 256; ++mask) {
        for (unsigned data = 0; data < 256; ++data) {
            VerilatedContext context;
            Vtop model(&context);
            model.enabled = mask;
            model.data_in = data;
            if (!model.eventsPending() || model.nextTimeSlot() != 1000) return 2;
            context.time(1000);
            model.eval();
            if (model.observed != (mask ^ data)) {
                std::fprintf(stderr, "mask=%u data=%u expected=%u actual=%u\n",
                             mask, data, mask ^ data, unsigned(model.observed));
                return 1;
            }
            if (!model.eventsPending() || model.nextTimeSlot() != 2000) return 3;
            context.time(2000);
            model.eval();
            model.final();
            if (!context.gotFinish() || model._aborted || model.eventsPending()) return 4;
        }
    }
    std::puts("65536 combinations matched");
}
