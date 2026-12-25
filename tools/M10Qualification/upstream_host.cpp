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

#ifndef VS_VPI_HOST
#define VS_VPI_HOST 0
#endif

// A model generated with --save-state writes its values here once the time step "+state_time=<t>" is over, and stops.
#ifdef VS_STATE_FILE
#include <cstdlib>
#include <string_view>
static unsigned long long state_time = ~0ULL;
#endif

// A driver that saves its model names the file. "+save_time=<t>" stops there; "+save_restore=1" starts from the file.
#ifdef VS_SAVE_FILE
#include <cstdlib>
#include <string>
static std::string plus_argument(int argc, char** argv, const std::string& name) {
    for (int i = 1; i < argc; ++i)
        if (std::string(argv[i]).rfind(name, 0) == 0) return argv[i] + name.size();
    return {};
}
static unsigned long long save_time = 0;
static bool save_restore = false;
#endif

#if VS_VPI_HOST
#include <algorithm>
// The application's registration routines. A driver may have none.
extern "C" __attribute__((weak)) void (*vlog_startup_routines[])(void);

// A self-driven model with VPI: time moves to the next model event or timed callback, whichever is first.
template<class Model>
int exercise(Model& model, VerilatedContext& context) {
    if (vlog_startup_routines)
        for (auto routine = vlog_startup_routines; *routine; ++routine) (*routine)();
    VerilatedVpi::callCbs(cbStartOfSimulation);
    const auto settle = [&] {
        do {
            model.eval();
            VerilatedVpi::clearEvalNeeded();
            VerilatedVpi::doInertialPuts();
            VerilatedVpi::callValueCbs();
        } while (VerilatedVpi::evalNeeded() && !context.gotFinish());
    };
    while (!context.gotFinish()) {
        VerilatedVpi::callCbs(cbAtStartOfSimTime);
        VerilatedVpi::callTimedCbs();
        do {
            settle();
            VerilatedVpi::callCbs(cbReadWriteSynch);
            VerilatedVpi::doInertialPuts();
        } while (VerilatedVpi::evalNeeded() && !context.gotFinish());
        VerilatedVpi::callCbs(cbReadOnlySynch);
        VerilatedVpi::callCbs(cbAtEndOfSimTime);
        if (context.gotFinish()) break;
        const uint64_t next = std::min<uint64_t>(VerilatedVpi::cbNextDeadline(), model.eventsPending() ? model.nextTimeSlot() : ~0ULL);
        if (next == ~0ULL) break;
        if (next <= context.time()) {
            std::fputs("NONADVANCING_DEADLINE\n", stderr);
            return 4;
        }
        context.time(next);
        VerilatedVpi::callCbs(cbNextSimTime);
    }
    VerilatedVpi::callCbs(cbEndOfSimulation);
    model.final();
    return model._aborted ? 1 : 0;
}
#else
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
#ifdef VS_STATE_FILE
            if (context.time() >= state_time) {
                model.save_state(VS_STATE_FILE);
                return 0;
            }
#endif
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
#ifdef VS_SAVE_FILE
        if (save_restore) {
            VerilatedRestore file;
            file.open(VS_SAVE_FILE);
            file >> model;
        } else
#endif
        {
            model.eval();
            trace_dump();
            context.timeInc(10 * VS_MULT);
        }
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
#ifdef VS_SAVE_FILE
            if (save_time && context.time() == save_time) {
                VerilatedSave file;
                file.open(VS_SAVE_FILE);
                file << model;
                std::puts("Exiting after save_model");
                return 0;
            }
#endif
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
#endif

// Use the upstream fatal assertion policy for the full simulation.
// Older contexts and host-contract fixtures lack this optional API.
template<class Context>
void configure_assertions(Context& context) {
    if constexpr (requires { context.fatalOnCastFailure(true); })
        context.fatalOnCastFailure(true);
}

// The counters belong to the model, so they are written while it still exists.
template <class Model>
int run(Model& model, VerilatedContext& context) {
    const int status = exercise(model, context);
#ifdef VS_COVERAGE_FILE
    context.coveragep()->forcePerInstance(VS_COVERAGE_PER_INSTANCE);
    if (constexpr std::string_view file = VS_COVERAGE_FILE; !file.empty()) context.coveragep()->write(std::string(file));
    else context.coveragep()->write();
#endif
    return status;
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
    if (!vsim_rt::run_seed) vsim_rt::sv_srandom(0); // +verilator+seed+ has set one
#ifdef VS_STATE_FILE
    for (int i = 1; i < argc; ++i)
        if (constexpr std::string_view name = "+state_time="; std::string_view(argv[i]).starts_with(name)) state_time = std::strtoull(argv[i] + name.size(), nullptr, 10);
#endif
#ifdef VS_SAVE_FILE
    save_time = std::strtoull(plus_argument(argc, argv, "+save_time=").c_str(), nullptr, 10);
    save_restore = !plus_argument(argc, argv, "+save_restore=").empty();
#endif
    // Verilator's test wrapper names its model "top". A generated main program (--binary) leaves it unnamed.
    // A null pointer, unlike a literal, can't stand for a bool member of an aggregate.
    if constexpr (std::is_constructible_v<Vt, VerilatedContext*, std::nullptr_t>) {
        Vt model(&context, VS_SELF_DRIVEN || VS_VPI_HOST ? "" : "top");
        return run(model, context);
    } else {
        Vt model(&context);
        return run(model, context);
    }
}
