// Changes inputs one at a time, some between the edges and some together with the clock.
#include "Vt.h"
#include <cstdint>
#include <cstdio>

int main() {
    VerilatedContext context;
    Vt model(&context);
    uint32_t r = 0x1234567, expected = 0;
    model.rst = 1;
    for (unsigned value : {11u, 27u, 93u}) {
        model.c = value;
        model.eval();
        if (model.observed != value + 1) return 9;
    }
    model.eval();
    model.rst = 0;
    for (int step = 0; step < 200000 && !context.gotFinish(); ++step) {
        r = r * 1664525 + 1013904223;
        switch ((r >> 16) % 29) {
            case 0: model.t0 = r >> 8 & 0xff; break;
            case 1: model.en = !model.en; break;
            case 2: model.at = r >> 12 & 15; break;
            case 3: model.wide[r >> 9 & 1] = r; break;
            case 4: model.wide[2] = r & 0xffff; break;
            case 5: model.slow = !model.slow; break;
            default: break;
        }
        if (step % 2) model.eval();
        const bool rises = !model.c0;
        model.c0 = !model.c0;
        if (rises) expected = model.t0;
        model.eval();
        context.timeInc(1);
        if (model.q != expected) {
            std::printf("step %d: q is %x instead of %x\n", step, unsigned(model.q), expected);
            return 1;
        }
    }
    model.final();
    return context.gotFinish() ? 0 : 1;
}
