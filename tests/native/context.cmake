# The embedding process must survive a fatal startup task and be able to
# distinguish the failed model from a second, healthy context.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/t.sv" [=[
`timescale 10ns/100ps
module t;
  initial begin
    if ($test$plusargs("bad")) begin
      $error("recoverable");
      $fatal(1, "fatal");
      $display("unreachable");
    end
    $finish;
  end
endmodule
]=])
file(WRITE "${root}/host.cpp" [=[
#include "Vt.h"
int main() {
    VerilatedContext bad, good;
    const char* args[] = {"test", "+bad"};
    bad.commandArgs(2, args);
    Vt first(&bad);
    if (bad.timeunit() != -8 || bad.timeprecision() != -10) return 4;
    if (!bad.gotError() || !bad.gotFinish() || bad.errorCount() != 2) return 2;
    Vt second(&good);
    if (good.gotError() || !good.gotFinish() || good.errorCount() != 0) return 3;
    return Verilated::gotError() || !bad.gotError();
}
]=])
execute_process(COMMAND "${CC_MODEL}" --cc --exe --build -O3 --top t --Mdir "${root}"
  "${root}/t.sv" "${root}/host.cpp" RESULT_VARIABLE result TIMEOUT 90)
if(NOT result STREQUAL "0")
  message(FATAL_ERROR "Embedded context build failed")
endif()
execute_process(COMMAND "${root}/Vt${EXT}" RESULT_VARIABLE result OUTPUT_VARIABLE out TIMEOUT 30)
if(NOT result STREQUAL "0" OR NOT out MATCHES "recoverable\nfatal\n%Fatal:" OR out MATCHES "unreachable")
  message(FATAL_ERROR "Host failure: ${result} ${out}")
endif()

# VSIM-M10-QUAL-025. A task reached on an edge must unwind the generated
# model only. A second edge after finish must not re-enter the process.
file(WRITE "${root}/edge.sv" [=[
module t(input logic clk, input logic [1:0] action);
  always @(posedge clk) begin
    case (action)
      0: $finish;
      1: $stop;
      2: $fatal(1, "fatal edge");
      3: $error("recoverable edge");
    endcase
    $display("continued");
  end
  final $display("final");
endmodule
]=])
# Isolate quoted includes from the two-state Vt.h beside host.cpp.
file(MAKE_DIRECTORY "${root}/clock-host")
file(WRITE "${root}/clock-host/edge.cpp" [=[
#include "Vt.h"
int main() {
    for (unsigned op = 0; op != 4; ++op) {
        VerilatedContext ctx;
        Vt model(&ctx);
        model.action = vsim_rt::Lv<2>::from({op}, {0});
        for (unsigned pulse = 0; pulse < 2; ++pulse) {
            model.clk = vsim_rt::lv_false();
            model.eval();
            model.clk = vsim_rt::lv_true();
            model.eval();
        }
        if (ctx.gotFinish() != (op != 3) || ctx.gotError() != (op != 0)) return 2;
        if (ctx.errorCount() != (op == 0 ? 0 : op == 3 ? 2 : 1)) return 3;
        model.final();
        model.final();
    }
}
]=])
execute_process(COMMAND "${CC_MODEL}" --cc --4state --verilator-compat --exe --build -O3
  --top t --Mdir "${root}/edge" "${root}/edge.sv" "${root}/clock-host/edge.cpp" RESULT_VARIABLE result TIMEOUT 90)
if(NOT result STREQUAL "0")
  message(FATAL_ERROR "Clocked task host build failed: ${result}")
endif()
execute_process(COMMAND "${root}/edge/Vt${EXT}" RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
string(REGEX REPLACE ": [^\n]*[/\\\\]edge\\.sv:" ": edge.sv:" out "${out}")
set(recover "recoverable edge\n%Error: edge.sv:7: Verilog $error\ncontinued\n")
set(expected "final\n%Error: edge.sv:5: Verilog $stop\nfinal\nfatal edge\n%Fatal: edge.sv:6: Verilog $fatal\nfinal\n${recover}${recover}final\n")
if(NOT result STREQUAL "0" OR NOT out STREQUAL "${expected}" OR NOT err STREQUAL "")
  message(FATAL_ERROR "Clocked task host: ${result} [${out}] [${err}]")
endif()

# VSIM-M10-QUAL-026. A task reached on an edge must unwind the generated
# model only. A second edge after finish must not re-enter the process.
file(WRITE "${root}/dual.sv" [=[
module t(input logic clk, input logic [2:0] action, input logic other);
  always @(posedge clk) begin
    case (action)
      0: $finish;
      1: $stop;
      2: $fatal(1, "fatal edge");
      3: $error("recoverable edge");
      4: assert (0);
    endcase
    if (action != 5) $display("continued");
  end
  // A separate clocked process exercises worker-side termination.
  always @(posedge clk) begin
    if (other) begin
      $fatal(1, "second cone");
      $display("unreachable");
    end
  end
  final $display("final");
endmodule
]=])
file(MAKE_DIRECTORY "${root}/dual-host")
file(WRITE "${root}/dual-host/dual.cpp" [=[
#include "Vt.h"
int main() {
    for (unsigned op = 0; op != 6; ++op) {
        VerilatedContext ctx;
        Vt model(&ctx);
        model.action = op;
        model.other = op == 5;
        for (unsigned pulse = 0; pulse < 2; ++pulse) {
            model.clk = 0;
            model.eval();
            model.clk = 1;
            model.eval();
        }
        if (ctx.gotFinish() != (op != 3) || ctx.gotError() != (op != 0)) return 2;
        if (ctx.errorCount() != (op == 0 ? 0 : op == 3 ? 2 : 1)) return 3;
        model.final();
        model.final();
    }
}
]=])
foreach(threads IN ITEMS 1 2)
  set(dir "${root}/dual-${threads}")
  execute_process(COMMAND "${CC_MODEL}" --cc --verilator-compat --exe --build -O3 --assert
    --threads "${threads}" --top t --Mdir "${dir}" "${root}/dual.sv" "${root}/dual-host/dual.cpp"
    RESULT_VARIABLE result TIMEOUT 90)
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "Two-state host build failed: ${result}")
  endif()
  if(threads EQUAL 2)
    file(READ "${dir}/Vt.h" code)
    if(NOT code MATCHES "run_bucket")
      message(FATAL_ERROR "Worker path was not generated")
    endif()
  endif()
  execute_process(COMMAND "${dir}/Vt${EXT}" RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
  string(REGEX REPLACE ": [^\n]*[/\\\\]dual\\.sv:" ": dual.sv:" out "${out}")
  set(recover "[0] %Error: dual.sv:7: top.t: recoverable edge\ncontinued\n")
  string(CONCAT expected "final\n%Error: dual.sv:5: Verilog $stop\nAborting...\nfinal\n"
    "fatal edge\n%Fatal: dual.sv:6: Verilog $fatal\nfinal\n${recover}${recover}final\n"
    "[0] %Error: dual.sv:8: Assertion failed in top.t: 'assert' failed.\n%Error: dual.sv:8: Verilog $stop\nAborting...\nfinal\nsecond cone\n%Fatal: dual.sv:15: Verilog $fatal\nfinal\n")
  if(NOT result STREQUAL "0" OR NOT out STREQUAL "${expected}" OR NOT err STREQUAL "")
    message(FATAL_ERROR "Two-state host (${threads} threads): ${result} [${out}] [${err}]")
  endif()
endforeach()
