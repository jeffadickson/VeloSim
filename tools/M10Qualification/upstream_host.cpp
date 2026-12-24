// Diagnostic host for plain simulator drivers only. Mirror the default v5.050
// fixed-step and event-driven schedules. No exit status or printed marker grants M10 credit.
#include "Vt.h"
#include <cstddef>
#include <cstdio>
#include <type_traits>
#ifdef VS_RUNTIME_TIMEOUT
#include <chrono>
#include <cstdlib>
#include <thread>
#endif

// Standalone screening callers retain the original defaults.
#ifndef VS_TIMING_LOOP
#define VS_TIMING_LOOP 0
#define VS_SIM_TIME 1100ULL
#define VS_MULT 1ULL
#endif

#ifndef VS_SELF_DRIVEN
#define VS_SELF_DRIVEN 0
#endif

#ifndef VS_TRACE
#define VS_TRACE 0
#endif

#ifndef VS_TRACE_FILE
#define VS_TRACE_FILE "dump.vcd"
#endif

template<class Model>
int exercise(Model& model, VerilatedContext& context) {
    if constexpr (requires { model.clk; }) model.clk = false;
    if constexpr (requires { model.fastclk; }) model.fastclk = false;
#if VS_TRACE
    [[maybe_unused]] bool trace_open = false;
    [[maybe_unused]] VerilatedVcdC tfp;
    // Verilator's own main program leaves tracing to the design. The file
    // then starts at the time step that calls $dumpvars, not at time zero.
    constexpr bool design_opens = VS_SELF_DRIVEN && requires { context.dumpPath(); };
    if constexpr (requires { model.trace(&tfp, 99); }) {
        model.trace(&tfp, 99);
        if constexpr (!design_opens) {
            tfp.open(VS_TRACE_FILE);
            trace_open = tfp.isOpen();
        }
    }
    auto trace_dump = [&]() {
        if constexpr (design_opens) {
            if (!trace_open && context.dumpPath()) {
                tfp.open(VS_TRACE_FILE);
                trace_open = tfp.isOpen();
            }
        }
        if (trace_open) tfp.dump(context.time());
    };
    auto trace_close = [&]() {
        if (trace_open) {
            tfp.close();
            trace_open = false;
        }
    };
#else
    auto trace_dump = [&]() {};
    auto trace_close = [&]() {};
#endif
    constexpr auto limit = VS_SIM_TIME * VS_MULT;
    if constexpr (VS_TIMING_LOOP) {
        // v5.050 _make_main bounds clocked runs only. Unclocked runs
        // drain model deadlines and remain subject to the wall timeout.
        while (!context.gotFinish()) {
            if constexpr (!VS_SELF_DRIVEN && requires { model.clk; })
                if (context.time() >= limit) break;
            model.eval();
            trace_dump();
            if (context.gotFinish()) break;
            const bool pending = model.eventsPending();
            auto next = pending ? model.nextTimeSlot() : ~0ULL;
            if (pending && next <= context.time()) {
                std::fputs("NONADVANCING_DEADLINE\n", stderr);
                trace_close();
                return 4;
            }
            if constexpr (!VS_SELF_DRIVEN && requires { model.clk; }) {
                // A coincident model deadline sees the new clock level.
                const auto edge = (context.time() / VS_MULT + 1) * VS_MULT;
                if (!pending || edge <= next) {
                    next = edge;
                    model.clk = !model.clk;
                }
            } else if (!pending) {
                break;
            }
            context.time(next);
        }
    } else {
        model.eval();
        trace_dump();
        context.timeInc(10 * VS_MULT);
    }
    while (!VS_TIMING_LOOP && !context.gotFinish() && context.time() < limit) {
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
            if (edge) {
                model.eval();
                trace_dump();
            }
            context.timeInc(VS_MULT);
        }
    }
    if (!context.gotFinish() && !(VS_SELF_DRIVEN && VS_TIMING_LOOP && !model.eventsPending())) {
        std::fputs("NO_FINISH\n", stderr);
        trace_close();
        return 3;
    }
    model.final();
    trace_dump();
    trace_close();
    if constexpr (requires { model._startup_peer_pending; }) {
        if (!model._aborted && model._startup_peer_pending) {
            std::fputs("VSIM_ORACLE: finish preempted a ready startup process\n", stderr);
            return 5;
        }
    }
    return model._aborted ? 1 : 0;
}

// Use the upstream fatal assertion policy for the full simulation.
// Older contexts and host-contract fixtures lack this optional API.
template<class Context>
void configure_assertions(Context& context) {
    if constexpr (requires { context.fatalOnCastFailure(true); })
        context.fatalOnCastFailure(true);
}

int main(int argc, char** argv) {
    VerilatedContext context;
    context.commandArgs(argc, argv);
    configure_assertions(context);
#ifdef VS_RUNTIME_TIMEOUT
    // Same contract as Verilator's --debug-runtime-timeout. A detached thread
    // also ends a run that is blocked in $system, and needs no POSIX alarm.
    std::thread([] {
        std::this_thread::sleep_for(std::chrono::seconds(VS_RUNTIME_TIMEOUT));
        std::printf("\n%%Error: Alarm signal received, '--debug-runtime-timeout %d' exceeded\n\nAborting...\n",
                    VS_RUNTIME_TIMEOUT);
        std::fflush(stdout);
        std::_Exit(1);
    }).detach();
#endif
    if (context.gotError()) return 1; // Invalid reset options must not start simulation.
    vsim_rt::sv_srandom(0);
    // Verilator's test wrapper names its model "top". A generated main leaves it unnamed.
    // A null pointer, unlike a literal, can't stand for a bool member of an aggregate.
    if constexpr (std::is_constructible_v<Vt, VerilatedContext*, std::nullptr_t>) {
        Vt model(&context, VS_SELF_DRIVEN ? "" : "top");
        return exercise(model, context);
    } else {
        Vt model(&context);
        return exercise(model, context);
    }
}
