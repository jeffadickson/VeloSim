// Fixed batch host: never infer success from an HDL marker. Preserve the model's
// abort state as a process failure and bound evaluation independently of HDL.
#include "Vtop.h"
#include <cstdio>
// Optional external observations avoid depending on the HDL print implementation.
template<class Model> void observe(const Model& model) {
    if constexpr (requires { model.audit_eq; model.audit_ne; model.audit_unk; })
        std::printf("eq=%llu neq=%llu unk=%llu\n", static_cast<unsigned long long>(static_cast<uint64_t>(model.audit_eq)),
            static_cast<unsigned long long>(static_cast<uint64_t>(model.audit_ne)), static_cast<unsigned long long>(static_cast<uint64_t>(model.audit_unk)));
    if constexpr (requires { model.audit_select; })
        std::printf("unknown=%llu\n", static_cast<unsigned long long>(static_cast<uint64_t>(model.audit_select)));
    if constexpr (requires { model.audit_code; })
        std::printf("code=%llu\n", static_cast<unsigned long long>(static_cast<uint64_t>(model.audit_code)));
}
int main(int argc, char** argv) {
    VerilatedContext context;
    context.commandArgs(argc, argv);
    // Establish the recorded campaign seed before construction executes HDL.
    vsim_rt::sv_srandom(0);
    Vtop model(&context);
    for (unsigned tick = 0; tick != 16 && !context.gotFinish(); ++tick) {
        model.eval();
        // A timed model advertises its next deadline in precision ticks.
        // Keep the evaluation budget independent of physical time.
        if (model.eventsPending()) {
            const auto next = model.nextTimeSlot();
            if (next <= context.time()) {
                std::fputs("NONADVANCING_MODEL_DEADLINE\n", stderr);
                return 125;
            }
            context.time(next);
        } else context.timeInc(1);
    }
    if (!context.gotFinish()) {
        std::fputs("AUDIT_EVAL_BUDGET_EXHAUSTED\n", stderr);
        return 124;
    }
    model.final();
    observe(model);
    return model._aborted ? 1 : 0;
}
