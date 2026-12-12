// Diagnostic host for plain simulator drivers only. Mirror the default v5.050
// clock schedule. No exit status or printed marker grants M10 credit.
#include "Vt.h"
#include <cstdio>

template<class Model>
int exercise(Model& model, VerilatedContext& context) {
    if constexpr (requires { model.clk; }) model.clk = false;
    if constexpr (requires { model.fastclk; }) model.fastclk = false;
    model.eval();
    context.timeInc(10);
    while (!context.gotFinish() && context.time() < 1100) {
        for (unsigned phase = 0; phase < 5; ++phase) {
            bool edge = false;
            if constexpr (requires { model.fastclk; }) {
                model.fastclk = !model.fastclk;
                edge = true;
            }
            if constexpr (requires { model.clk; }) {
                if (!phase) {
                    model.clk = !model.clk;
                    edge = true;
                }
            }
            if (edge) model.eval();
            context.timeInc(1);
        }
    }
    if (!context.gotFinish()) {
        std::fputs("NO_FINISH\n", stderr);
        return 3;
    }
    model.final();
    return model._aborted ? 1 : 0;
}

int main(int argc, char** argv) {
    VerilatedContext context;
    context.commandArgs(argc, argv);
    vsim_rt::sv_srandom(0);
    Vt model(&context);
    return exercise(model, context);
}
