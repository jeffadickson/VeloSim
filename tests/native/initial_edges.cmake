# A single sampled edge may release only the currently armed continuation.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/wait.sv" [=[
module t;
  bit clk = 0;
  int value;
  int sampled;
  always #2 clk = ~clk;
  always @(posedge clk) sampled <= value;
  initial begin
    value = 3;
    @(posedge clk);
    value <= 5;
    @(posedge clk);
    $display("A %0d %0d %0d", $time, value, sampled);
    repeat (2) @(negedge clk);
    $display("B %0d %0d", $time, sampled);
    @(clk) $display("C %0d", $time);
    @(negedge clk);
    $finish;
  end
  initial begin
    @(negedge clk);
    $display("D %0d %0d", $time, sampled);
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --top t --timing --Mdir "${root}/model"
  "${root}/wait.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "event control build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 30)
string(REPLACE "\r" "" out "${out}")
string(STRIP "${out}" out)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "D 4 3\nA 6 5 3\nB 12 5\nC 14")
  message(FATAL_ERROR "event trace ${rc} [${out}]")
endif()
function(reject name body)
  file(WRITE "${root}/${name}.sv" "module t(input bit c, input bit [3:0] bus); initial begin ${body} end endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --top t ${ARGN}
    --Mdir "${root}/${name}" "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*${name}.sv:" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missed ${name} ${rc} ${err}")
  endif()
endfunction()
reject(disabled "@(posedge c);" --no-timing)
reject(vector "@(bus);")
reject(condition "@(posedge c iff bus[0]);")
reject(dynamic "repeat (bus) @(posedge c);")
reject(mixed "@(posedge c); #1 $finish;")
reject(workers "@(posedge c);" --threads 2)

# A nonblocking update before the first wait lands while the process waits.
file(WRITE "${root}/prefix.sv" "module t; bit c; bit [3:0] n; initial begin n <= 1; if (n != 0) $stop; @(posedge c); $display(\"%0d\", n); $finish; end initial #3 c = 1; endmodule\n")
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --timing --verilator-compat --top t
  --Mdir "${root}/prefix" "${root}/prefix.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "prefix build ${rc} [${err}]")
endif()
execute_process(COMMAND "${root}/prefix/Vt${EXT}" RESULT_VARIABLE rc
  OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "1\n" OR NOT err STREQUAL "")
  message(FATAL_ERROR "prefix trace ${rc} [${out}] [${err}]")
endif()

# Coincident changes must not wake a second wait armed by this same sample.
file(WRITE "${root}/ports.sv" [=[
module t(input bit a, b, output int progress);
  initial begin
    @(posedge a) progress = 1;
    @(posedge b) progress = 2;
    repeat (7) @(negedge a);
    progress = 3;
    @(b) progress = 4;
  end
endmodule
]=])
file(WRITE "${root}/ports.cpp" [=[
#include "Vt.h"
#include <random>
#include <cstdio>
int main() {
    std::mt19937 rng(2238);
    for (unsigned trial = 0; trial < 32; ++trial) {
        VerilatedContext context;
        Vt model(&context);
        unsigned state = 0, falls = 0;
        bool a = false, b = false;
        for (unsigned i = 0; i < 256; ++i) {
            const bool x = i == 0 || (rng() & 1);
            const bool y = i == 0 || (rng() & 1);
            if (state == 0 && !a && x) ++state;
            else if (state == 1 && !b && y) ++state;
            else if (state == 2 && a && !x && ++falls == 7) ++state;
            else if (state == 3 && b != y) ++state;
            model.a = a = x;
            model.b = b = y;
            for (int repeat = 0; repeat < 2; ++repeat) {
                model.eval();
                if (context.gotError() || context.gotFinish() || model.progress != state) {
                    std::fprintf(stderr, "trial %u sample %u got %u expected %u\n",
                                 trial, i, unsigned(model.progress), state);
                    return 1;
                }
            }
        }
        if (state != 4) return 2;
        model.final();
    }
}
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --timing --exe --build -O3 --top t
  --Mdir "${root}/ports" "${root}/ports.sv" "${root}/ports.cpp"
  RESULT_VARIABLE rc TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "port transition model build failed")
endif()
execute_process(COMMAND "${root}/ports/Vt${EXT}" RESULT_VARIABLE rc TIMEOUT 30)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "port transition mismatch ${rc}")
endif()

# The waiter must ignore its own write and observe the response.
# The detached task must see the parent update before it starts.
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --timing --verilator-compat --top t
  --Mdir "${root}/armed" "${CMAKE_CURRENT_LIST_DIR}/armed_waits.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "armed waits build ${rc} [${err}]")
endif()
execute_process(COMMAND "${root}/armed/Vt${EXT}" RESULT_VARIABLE rc
  OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "observed 1 7\n" OR NOT err STREQUAL "")
  message(FATAL_ERROR "armed waits trace ${rc} [${out}] [${err}]")
endif()
reject(delay_prefix "#(bus) @(posedge c);")
reject(distinct "@(posedge c or negedge bus[0]);")
# A dropped NBA event used to let this model exit successfully.
file(WRITE "${root}/lost.sv" "module t; event done; initial @done $stop; initial ->> done; endmodule\n")
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --timing --verilator-compat --top t
  --Mdir "${root}/lost" "${root}/lost.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 30)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VFE_UNSUPPORTED_EVENT_TRIGGER .*lost.sv:1:" OR EXISTS "${root}/lost/Vt.h")
  message(FATAL_ERROR "missing event diagnostic ${rc} [${err}]")
endif()
