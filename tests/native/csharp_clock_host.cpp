// Runs a probe whose clock is an input of the model.
#include "Vt.h"

int main(int argc, char** argv) {
    VerilatedContext context;
    context.commandArgs(argc, argv);
    Vt model(&context);
    model.clk = 0;
    for (int step = 0; step < 200 && !context.gotFinish() && !context.gotError(); ++step) {
        model.eval();
        context.timeInc(5);
        model.clk = !model.clk;
    }
    const bool finished = context.gotFinish() && !context.gotError();
    model.final();
    return finished ? 0 : 1;
}
