// VSIM-M10-QUAL-006. Change the host inputs independently on both sides
// of release. A released variable holds its value while a net tracks its driver.
#include "Vtop.h"
#include <cstdio>

int main() {
    for (unsigned source = 0; source < 256; ++source) {
        for (unsigned driver = 0; driver < 256; ++driver) {
            VerilatedContext context;
            Vtop model(&context);
            model.source = source;
            model.driver = driver;
            model.eval();
            if (model.observed != source || model.held != source) {
                std::fprintf(stderr, "forced source=%u driver=%u net=%u variable=%u\n",
                             source, driver, unsigned(model.observed), unsigned(model.held));
                return 1;
            }
            context.time(1000);
            model.eval();
            if (model.observed != (driver ^ 255) || model.held != source) return 2;
            model.source = source ^ 255;
            model.driver = driver ^ 255;
            model.eval();
            if (model.observed != driver || model.held != source) return 3;
            context.time(2000);
            model.eval();
            model.final();
            if (!context.gotFinish() || model._aborted || model.eventsPending()) return 4;
        }
    }
    std::puts("65536 force/release combinations matched");
}
