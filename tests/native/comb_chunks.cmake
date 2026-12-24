# Exercise dependencies crossing helper boundaries through normal host pins.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/probe.cpp" [=[
#include "Vprobe.h"
#include <random>
int main() {
    VerilatedContext ctx;
    Vprobe model(&ctx);
    std::mt19937 rng(6501);
    // Sweep every lane and two out-of-range selectors with independent data.
    for (unsigned n = 0; n <= 1025; ++n) {
        const uint32_t x = rng();
        model.data = x;
        model.sel = n;
        model.eval();
        const uint32_t expected = n && n <= 1024 ? (x ^ n) : x;
        if (model.result != expected || ctx.gotError()) return 1;
    }
}
]=])
foreach(size IN ITEMS 4 1024)
  set(src "module t(input int unsigned data, sel, output wire [31:0] result);\nwire [31:0] w0 = data;\n")
  foreach(i RANGE 1 ${size})
    math(EXPR prev "${i}-1")
    string(APPEND src "wire [31:0] w${i} = sel == ${i} ? data ^ ${i} : w${prev};\n")
  endforeach()
  string(APPEND src "assign result = w${size};\nendmodule\n")
  file(WRITE "${root}/probe.sv" "${src}")
  set(args --cc --top t --prefix Vprobe --verilator-compat --Mdir "${root}/m${size}")
  execute_process(COMMAND "${CC_MODEL}" ${args} "${root}/probe.sv"
    RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 30)
  if(NOT rc STREQUAL "0")
    message(FATAL_ERROR "emission ${rc} ${err}")
  endif()
  file(READ "${root}/m${size}/Vprobe.h" header)
  string(REGEX MATCH "void _(comb_part0_1|settle_part1)\\(" second "${header}")
  if(size EQUAL 4)
    if(second)
      message(FATAL_ERROR "small model unexpectedly split")
    endif()
  elseif(NOT second)
    message(FATAL_ERROR "large model still monolithic")
  endif()
endforeach()
execute_process(COMMAND "${CC_MODEL}" ${args} --exe --build "${root}/probe.sv" "${root}/probe.cpp"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "native build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/m1024/Vprobe${EXT}" RESULT_VARIABLE rc TIMEOUT 30)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "cross-boundary corruption ${rc}")
endif()
