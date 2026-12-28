# Independent wakeups share a calendar with static deadlines. A relative
# delay begins at predicate satisfaction, including after NBA commit.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/relative.sv" [=[
module t;
  bit flags[3:0];
  int index = 2;
  int result;
  initial begin
    wait(flags[index]);
    #3 result = 1;
    #2 $display("A %0d %0d", $time, result);
  end
  initial wait(flags[1]) #1 $display("B %0d %0d", $time, result);
  initial begin
    #4 flags[2] <= 1;
    #1 flags[1] = 1;
    #2;
    #0 $display("C %0d %0d", $time, result);
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --timing --top t --Mdir "${root}/model"
  "${root}/relative.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "relative build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 30)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "B 6 0\nC 7 1\nA 9 1\n")
  message(FATAL_ERROR "relative trace ${rc} [${out}]")
endif()

# Arm the timer from a host pin at arbitrary ticks, including near the
# reserved sentinel. Intermediate evals must not postpone the deadline.
file(WRITE "${root}/timer.sv" [=[
module t(input bit ready, output bit done);
  initial begin
    wait(ready);
    #3 done = 1;
  end
endmodule
]=])
file(WRITE "${root}/timer.cpp" [=[
#include "Vtimer.h"
#include <random>
int main() {
    std::mt19937 rng(2238);
    for (int n = 0; n < 256; ++n) {
        VerilatedContext ctx;
        Vtimer model(&ctx);
        const uint64_t start = 1 + rng() % 100000;
        if (model.eventsPending()) return 1;
        model.ready = 1;
        for (unsigned i = 0; i <= 3; ++i) {
            ctx.time(start + i);
            model.eval();
            model.eval();
            if (model.done != (i == 3) || ctx.gotError()) return 2;
            if (model.nextTimeSlot() != (i == 3 ? ~0ULL : start + 3)) return 3;
        }
    }
    for (bool overflow : {false, true}) {
        VerilatedContext ctx;
        Vtimer model(&ctx);
        model.ready = 1;
        ctx.time(overflow ? ~0ULL - 3 : 10);
        model.eval();
        if (!overflow) { ctx.time(14); model.eval(); }
        if (!ctx.gotError() || !ctx.gotFinish() || model.eventsPending() || model.done) return 4;
    }
}
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --exe --build --top t --prefix Vtimer
  --verilator-compat --timing --timescale 1ns/1ns --Mdir "${root}/timer"
  "${root}/timer.sv" "${root}/timer.cpp" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "timer build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/timer/Vtimer${EXT}" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 30)
string(REPLACE "\r" "" err "${err}")
if(NOT rc STREQUAL "0" OR NOT err STREQUAL "VSIM_MISSED_DEADLINE\nVSIM_WAIT_DEADLINE_OVERFLOW\n")
  message(FATAL_ERROR "timer result ${rc} [${err}]")
endif()
