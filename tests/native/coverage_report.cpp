// Runs a self-driven model and writes its coverage data to the file named by the first argument.
#include "Vt.h"
#include <cstdio>

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    VerilatedContext context;
    context.coveragep()->forcePerInstance(argv[2][0] == '1');
    Vt model(&context);
    while (!context.gotFinish() && !context.gotError()) {
        model.eval();
        if (context.gotFinish() || !model.eventsPending()) break;
        context.time(model.nextTimeSlot());
    }
    model.final();
    if (!context.gotFinish() || context.gotError()) return 1;
    context.coveragep()->write(argv[1]);
    return 0;
}
