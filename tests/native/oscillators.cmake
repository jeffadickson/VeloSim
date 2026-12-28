# Both clocks toggle on falling edges of a. Read b on rising edges
# to avoid active-region races and check the previous count after NBA.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/clocks.sv" [=[
module t;
  bit a = 0;
  bit b = 0;
  int n = 0;
  always #2 a = ~a;
  always #4 b = !b;
  always @(posedge a) begin
    $display("%0d %0d %0d", $time, n, b);
    n <= n + 1;
    if (n == 3) $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --top t --prefix Vprobe --timing
  --timescale 1ns/1ps --Mdir "${root}/model" "${root}/clocks.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "oscillator build: ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vprobe${EXT}" RESULT_VARIABLE rc
  OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "2 0 0\n6 1 1\n10 2 0\n14 3 1\n" OR NOT err STREQUAL "")
  message(FATAL_ERROR "clock trace: ${rc} [${out}] [${err}]")
endif()

# Unsupported periodic forms must fail before any model can run.
function(reject name body)
  file(WRITE "${root}/${name}.sv" "module t; bit a,b; ${body} endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --top t ${ARGN}
    --Mdir "${root}/${name}" "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*${name}.sv:" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missed ${name}: ${rc} ${err}")
  endif()
endfunction()
reject(zero "always #0 a = ~a;")
reject(ff "always_ff #2 a = ~a;")
reject(disabled "always #2 a = ~a;" --no-timing)
reject(other "always #2 a = ~b;")
reject(duplicate "always #2 a = ~a; always #4 a = ~a;")
reject(nba "always #2 a <= ~a;")
reject(overflow "always #18446744073709551615 a = ~a;")

reject(four "always #2 a = ~a;" --4state)
reject(mixed_driver "always #2 a = ~a; initial #5 a = 0;")

# Exercise the model API at deadlines and between them. Floor division
# determines both free-running levels independently of event selection.
file(WRITE "${root}/api.sv" [=[
module t(output wire x, output wire y);
  bit a = 0, b = 0;
  always #3 a = !a;
  always #5 b = ~b;
  assign x = a;
  assign y = b;
endmodule
]=])
file(WRITE "${root}/api.cpp" [=[
#include "Vapi.h"
#include <algorithm>
#include <random>
int main() {
    VerilatedContext ctx;
    Vapi model(&ctx);
    std::mt19937 rng(2238);
    for (uint64_t tick = 0; tick <= 3000; ++tick) {
        ctx.time(tick);
        const auto repeats = 1 + rng() % 4;
        for (unsigned i = 0; i < repeats; ++i) {
            model.eval();
            if (!model.eventsPending() || ctx.gotFinish()) return 1;
            if (model.x != (tick / 3 % 2) || model.y != (tick / 5 % 2)) return 2;
            auto next = std::min((tick / 3 + 1) * 3, (tick / 5 + 1) * 5);
            if (model.nextTimeSlot() != next) return 3;
        }
    }
    ctx.time(model.nextTimeSlot() + 1);
    model.eval();
    return ctx.gotFinish() && ctx.gotError() && !model.eventsPending() ? 0 : 4;
}
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --exe --build --top t --prefix Vapi
  --verilator-compat --timing --Mdir "${root}/api" "${root}/api.sv" "${root}/api.cpp"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "clock API build: ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/api/Vapi${EXT}" RESULT_VARIABLE rc
  OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
if(NOT rc STREQUAL "0" OR NOT err STREQUAL "VSIM_OSCILLATOR_DEADLINE\n")
  message(FATAL_ERROR "clock API result: ${rc} [${out}] [${err}]")
endif()

# Equivalent initial-forever clocks exercise the same host contract.
# Start b high to make a lost or repeated initializer visible.
file(WRITE "${root}/loops.sv" [=[
module t(output wire x, output wire y);
  bit a, b;
  initial forever #3 a = !a;
  initial begin
    b = 1;
    forever begin
      #(5) b = ~b;
    end
  end
  assign x = a;
  assign y = !b;
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --exe --build --top t --prefix Vapi
  --verilator-compat --timing --Mdir "${root}/loops" "${root}/loops.sv" "${root}/api.cpp"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "forever API build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/loops/Vapi${EXT}" RESULT_VARIABLE rc
  OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
if(NOT rc STREQUAL "0" OR NOT err STREQUAL "VSIM_OSCILLATOR_DEADLINE\n")
  message(FATAL_ERROR "forever API result ${rc} [${out}] [${err}]")
endif()
reject(loop_zero "initial forever #(0) a = ~a;")
reject(loop_other "initial forever #2 a = ~b;")
reject(loop_nba "initial forever #2 a <= ~a;")
reject(loop_disabled "initial forever #2 a = ~a;" --no-timing)
reject(loop_duplicate "initial forever #2 a = ~a; always #3 a = ~a;")
reject(loop_dynamic "initial forever #(b) a = ~a;")
