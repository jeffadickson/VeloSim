// Changes the inputs of the model at both clock levels.
#include "Vt.h"

int main(int argc, char** argv) {
    VerilatedContext context;
    context.commandArgs(argc, argv);
    Vt model(&context);
    uint32_t random = 0x1234567;
    model.clk = 0;
    model.s = random;
    model.hold = 0;
    for (int step = 0; step < 5000 && !context.gotFinish(); ++step) {
        model.eval();
        context.timeInc(1);
        random = random * 1664525 + 1013904223;
        if (step % 5 == 4) model.clk = !model.clk;
        else if (random >> 30) model.s = model.s ^ (1U << (random >> 24 & 31));
        if (step % 7 == 3) model.hold = random >> 29 & 1;
    }
    model.final();
    return context.gotFinish() ? 0 : 1;
}
