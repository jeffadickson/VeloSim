# Bare nondecimal operands retain their width. The monitor must not
# retrigger on time alone, but re-enabling forces the current value.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/monitor.sv" [=[
`timescale 1ns/1ns
module t;
  bit [7:0] x = 1;
  initial begin
    $monitor("%0t %0d", $time, x);
    #1 x = 1;
    #1 x <= 2;
    #1 $monitoroff;
    #1 $monitoron;
    #1 $monitoroff;
    $strobeb(x, "b");
    $strobeo(x, "o");
    $strobeh(x, "h");
    $strobe("%0h", x);
    #1 $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --top t --timing --Mdir "${root}/model"
  "${root}/monitor.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "monitor build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 10)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "0 1\n2 2\n4 2\n00000010b\n002o\n02h\n2\n")
  message(FATAL_ERROR "monitor trace ${rc} [${out}]")
endif()

# With no time argument, re-enable must print even when data has
# not changed. A lossy conversion must not hide an operand change.
file(WRITE "${root}/values.sv" [=[
module t;
  int x = 65;
  bit [95:0] w;
  initial begin
    $monitor("%c %0h", x, w);
    #1 x = 321;
    #1 $monitoroff;
    #1 $monitoron;
    #1 w = 96'h10000000000000000;
    #1 w = 96'h10000000000000000;
    #1 $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --top t --timing --Mdir "${root}/values"
  "${root}/values.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "values build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/values/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 10)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "A 0\nA 0\nA 0\nA 10000000000000000\n")
  message(FATAL_ERROR "values trace ${rc} [${out}]")
endif()

# Compare the model's output against input transitions, including repeated
# evals and data changes that are invisible in the low byte.
file(WRITE "${root}/probe.sv" [=[
module t(input bit [15:0] x);
  initial $monitor("%0d %c", $time, x);
endmodule
]=])
file(WRITE "${root}/probe.cpp" [=[
#include "Vprobe.h"
#include <fstream>
#include <random>
int main() {
    VerilatedContext ctx;
    Vprobe model(&ctx);
    std::mt19937 rng(2238);
    std::ofstream expected("expected.txt");
    unsigned x = 65;
    for (unsigned i = 0; i < 4096; ++i) {
        const auto previous = x;
        switch (rng() % 4) {
            case 0: x ^= 256; break;
            case 1: x = 65 + rng() % 26; break;
            default: break;
        }
        if (!i || x != previous) expected << i << ' ' << char(x & 255) << '\n';
        ctx.time(i);
        model.x = x;
        model.eval();
        model.eval();
    }
    expected.close();
    return expected && !ctx.gotError() ? 0 : 1;
}
]=])
execute_process(COMMAND "${CC_MODEL}" --cc --exe --build --top t --prefix Vprobe
  --verilator-compat --timescale 1ns/1ns --Mdir "${root}/probe" "${root}/probe.sv" "${root}/probe.cpp"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "monitor probe build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/probe/Vprobe${EXT}" WORKING_DIRECTORY "${root}"
  RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 10)
file(READ "${root}/expected.txt" expected)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected)
  file(WRITE "${root}/actual.txt" "${out}")
  message(FATAL_ERROR "monitor probe mismatch ${rc} in ${root}")
endif()
