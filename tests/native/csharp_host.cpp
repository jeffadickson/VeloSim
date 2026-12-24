// Strict qualification entry point for single-thread Vt probes with an
// explicit $finish contract. Quiescence alone cannot qualify a test.
#include "Vt.h"
#include <cstdio>

int main(int argc, char** argv) {
    VerilatedContext context;
    context.commandArgs(argc, argv);
    if (context.gotError()) return 1; // Invalid reset options must not start simulation.
    Vt model(&context);
    while (!context.gotFinish() && !context.gotError() && !model._aborted) {
        model.eval();
        if (context.gotFinish() || context.gotError() || model._aborted || !model.eventsPending()) break;
        const auto next = model.nextTimeSlot();
        if (next <= context.time()) {
            std::fputs("VSIM_INVALID_DEADLINE\n", stderr);
            return 2;
        }
        context.time(next);
    }
    const bool finished = context.gotFinish();
    model.final();
    if (model._aborted || context.gotError()) return 1;
    if (finished) return 0;
    std::fputs("VSIM_MISSING_FINISH\n", stderr);
    return 3;
}
