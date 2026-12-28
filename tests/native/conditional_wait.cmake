# Run the original P0 reproducer before exercising more scheduling regions.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
set(OUT "${root}/minimal")
include("${CMAKE_CURRENT_LIST_DIR}/../../verification/m10/wait-condition.cmake")

file(WRITE "${root}/wake.sv" [=[
module t;
  bit a, b, c, d;
  int seen;
  initial begin
    wait (1) seen = 1;
    wait (b) seen = seen + 1;
    wait (c) d <= 1;
    wait (d) $display("%0d %0d", $time, seen);
  end
  initial wait (a) b = 1;
  initial wait (0) $stop;
  initial begin
    #2 a = 1;
    #0 $display("%0d %0d", $time, seen);
    #1 c <= 1;
    #1 a = 0;
    #1 a = 1;
    #1 $display("%0d %0d", $time, seen);
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --timing --top t --Mdir "${root}/model"
  "${root}/wake.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "wake build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 30)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "2 2\n3 2\n6 2\n")
  message(FATAL_ERROR "wait trace ${rc} [${out}]")
endif()

# Dynamic suspension needs a different continuation than the static calendar.
function(reject name body)
  file(WRITE "${root}/${name}.sv" "module t; bit a; bit flags[2]; int i; initial begin ${body} end endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --timing --top t
    --Mdir "${root}/${name}" "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*${name}.sv:" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missed ${name} ${rc} ${err}")
  endif()
endfunction()
reject(zero "wait(a); #0 $finish;")
reject(variable "wait(a); #(a) $finish;")
reject(nested "if(a) wait(!a) $finish;")
reject(effect "wait($urandom()) $finish;")
reject(index_effect "wait(flags[i++]) $finish;")
reject(compound_effect "wait((a = 1)) $finish;")

# Each wait must release at the first matching change. Vary the gap
# and alternate active and NBA updates without changing the time oracle.
set(seed 2238)
set(now 0)
set(expected "")
set(source "module t; int value; initial begin\n")
set(reader "initial begin\n")
foreach(i RANGE 1 24)
  math(EXPR seed "(1664525 * ${seed} + 1013904223) & 0xffffffff")
  math(EXPR gap "1 + ((${seed} >> 16) % 11)")
  math(EXPR now "${now} + ${gap}")
  math(EXPR nba "${i} % 2")
  set(op "=")
  if(nba)
    set(op "<=")
  endif()
  string(APPEND source "#${gap} value ${op} ${i};\n")
  string(APPEND reader "wait(value == ${i}) $display(\"%0d %0d\", $time, value);\n")
  string(APPEND expected "${now} ${i}\n")
endforeach()
file(WRITE "${root}/chain.sv" "${source}#1 $finish; end\n${reader}end endmodule\n")
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --timing --top t --Mdir "${root}/chain"
  "${root}/chain.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "chain build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/chain/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 30)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected)
  message(FATAL_ERROR "wait seed 2238 ${rc} [${out}] expected [${expected}]")
endif()

# Host pins can change when there is no pending timed event. Repeated
# evaluation at the same tick must not replay an already consumed wait.
file(WRITE "${root}/pins.sv" [=[
module t(input bit ready, output int observed);
  initial begin
    wait (ready) observed = observed + 1;
    wait (!ready) observed = observed + 2;
  end
endmodule
]=])
file(WRITE "${root}/pins.cpp" [=[
#include "Vpins.h"
int main() {
    VerilatedContext ctx;
    Vpins model(&ctx);
    model.ready = 0;
    model.eval();
    if (model.observed != 0) return 1;
    model.ready = 1;
    model.eval();
    model.eval();
    if (model.observed != 1) return 2;
    model.ready = 0;
    model.eval();
    model.ready = 1;
    model.eval();
    return model.observed == 3 && !ctx.gotError() ? 0 : 3;
}
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --exe --build --top t --prefix Vpins
  --verilator-compat --timing --Mdir "${root}/pins" "${root}/pins.sv" "${root}/pins.cpp"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "pins build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/pins/Vpins${EXT}" RESULT_VARIABLE rc TIMEOUT 30)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "wait pin transition ${rc}")
endif()
