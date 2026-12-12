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
execute_process(COMMAND "${root}/Vt${EXT}" RESULT_VARIABLE result OUTPUT_VARIABLE out TIMEOUT 5)
if(NOT result STREQUAL "0" OR NOT out MATCHES "recoverable\nfatal\n%Fatal:" OR out MATCHES "unreachable")
  message(FATAL_ERROR "Host failure: ${result} ${out}")
endif()
