# An independent startup slot coincides with a rising edge at 3. Both
# active and inactive observations must precede the design NBA commit.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/calendar.sv" [=[
module t;
  bit clk = 0;
  int count;
  int other;
  always #3 clk = ~clk;
  always @(posedge clk) count <= count + 1;
  initial begin
    #1 $display("A %0d %0d", $time, count);
    #2 other <= 9;
    $display("B %0d %0d %0d", $time, count, other);
    #0 $display("C %0d %0d %0d", $time, count, other);
    #1 $display("D %0d %0d %0d", $time, count, other);
    #6 $display("E %0d %0d", $time, count);
    #1 $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --top t --timing --Mdir "${root}/model"
  "${root}/calendar.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "calendar build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 30)
string(REPLACE "\r" "" out "${out}")
string(STRIP "${out}" out)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "A 1 0\nB 3 0 0\nC 3 0 0\nD 4 1 9\nE 10 2")
  message(FATAL_ERROR "calendar trace ${rc} [${out}]")
endif()

# The clock must keep running between sparse startup deadlines even
# when no process is sensitive to an edge.
file(WRITE "${root}/simple.sv" [=[
module t;
  bit a;
  always #2 a = ~a;
  initial #5 $finish;
  initial #3 $display("%0d %0d", $time, a);
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --top t --timing --Mdir "${root}/simple"
  "${root}/simple.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "simple clock build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/simple/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 30)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "3 1\n")
  message(FATAL_ERROR "simple clock trace ${rc} [${out}]")
endif()

# Probe every tick, including ticks that are not deadlines. Repeated
# evaluation must neither consume future slots nor repeat a due slot.
file(WRITE "${root}/api.sv" [=[
module t(output wire x, output wire [31:0] y);
  bit a;
  int n;
  always #3 a = ~a;
  initial begin
    #1 n = n + 1;
    #2 n = n + 1;
    #7 n = n + 1;
    #21 n = n + 1;
  end
  assign x = a;
  assign y = n;
endmodule
]=])
file(WRITE "${root}/api.cpp" [=[
#include "Vapi.h"
#include <random>
int main() {
    VerilatedContext ctx;
    Vapi model(&ctx);
    std::mt19937 rng(2238);
    for (uint64_t tick = 0; tick <= 3000; ++tick) {
        ctx.time(tick);
        uint64_t next = 3 * (tick / 3 + 1);
        unsigned count = 0;
        for (unsigned due : {1u, 3u, 10u, 31u}) {
            if (due <= tick) ++count;
            else if (due < next) next = due;
        }
        const unsigned repeats = 1 + rng() % 4;
        for (unsigned i = 0; i < repeats; ++i) {
            model.eval();
            if (!model.eventsPending() || model.nextTimeSlot() != next) return 1;
            if (model.x != tick / 3 % 2 || model.y != count) return 2;
        }
    }
    // Skip the first startup deadline while still preceding the clock.
    VerilatedContext fresh;
    Vapi missed(&fresh);
    fresh.time(2);
    missed.eval();
    return fresh.gotFinish() && fresh.gotError() && !missed.eventsPending() ? 0 : 3;
}
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --exe --build --top t --prefix Vapi
  --verilator-compat --timing --Mdir "${root}/api" "${root}/api.sv" "${root}/api.cpp"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "calendar API build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/api/Vapi${EXT}" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 30)
if(NOT rc STREQUAL "0" OR NOT err STREQUAL "VSIM_OSCILLATOR_DEADLINE\n")
  message(FATAL_ERROR "calendar API ${rc} [${err}]")
endif()

# A blocking clock transition must sample pre-NBA data. An NBA clock
# samples committed data. Both transitions share the same native model.
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --top t --timing --verilator-compat
  --Mdir "${root}/finite" "${CMAKE_CURRENT_LIST_DIR}/finite_edges.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "finite edge build ${rc} [${err}]")
endif()
execute_process(COMMAND "${root}/finite/Vt${EXT}" RESULT_VARIABLE rc
  OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "decimal [       1] [1]\nedges 31 2 1 3\n" OR NOT err STREQUAL "")
  message(FATAL_ERROR "finite edge result ${rc} [${out}] [${err}]")
endif()

# A host-driven clock cannot be inferred from an unrelated timed write.
file(WRITE "${root}/external.sv" [=[
module t(input bit clk);
  int a,b;
  initial #1 a=7;
  always @(posedge clk) b<=a;
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --timing --verilator-compat --top t
  --Mdir "${root}/external" "${root}/external.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 30)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*external.sv:.*external-only edge")
  message(FATAL_ERROR "external clock accepted ${rc} [${err}]")
endif()
