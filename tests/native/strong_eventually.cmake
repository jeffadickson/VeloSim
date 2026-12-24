# A hit discharges every live attempt. Reset can invalidate attempts
# between clock edges and final() may be called repeatedly by API hosts.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/prop.sv" [=[
module t(input bit clk,rst,ok, output int good,bad);
 assert property (@(posedge clk) disable iff(rst) s_eventually ok)
    good++; else bad++;
endmodule
]=])
file(WRITE "${root}/host.cpp" [=[
#include "Vprop.h"
#include <cstdio>
#include <random>
#include <vector>
int main() {
    VerilatedContext ctx;
    Vprop m(&ctx);
    std::mt19937 rng(7601);
    std::vector<unsigned> live;
    unsigned good=0;
    for(unsigned i=0; i<4096; ++i) {
        ctx.time(i);
        m.clk=i%2;
        m.rst=i<4080 && rng()%11==0;
        m.ok=i<4080 && rng()%5==0;
        if(m.rst) live.clear();
        else if(m.clk) {
            live.push_back(i);
            if(m.ok) { good+=live.size(); live.clear(); }
        }
        for(unsigned n=1+rng()%3; n; --n) {
            m.eval();
            if(m.good!=good || m.bad || ctx.gotError()) {
                std::fprintf(stderr,"tick %u observed %u expected %u\n",i,m.good,good);
                return 1;
            }
        }
    }
    for(int i=0;i<2;++i) {
        m.final();
        if(m.good!=good || m.bad!=live.size() || ctx.gotError()) return 2;
    }
}
]=])
execute_process(COMMAND "${CC_MODEL}" --cc --exe --build --top t --prefix Vprop
  --verilator-compat --timing --Mdir "${root}/prop" "${root}/prop.sv" "${root}/host.cpp"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "property build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/prop/Vprop${EXT}" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 30)
if(NOT rc STREQUAL "0" OR NOT err STREQUAL "")
  message(FATAL_ERROR "property result ${rc} [${err}]")
endif()

# A bounded wait fails at its last clock tick, and what is still open at the end fails there.
foreach(name IN ITEMS bounded unresolved)
  set(bounds "")
  if(name STREQUAL "bounded")
    set(bounds "[1:2]")
  endif()
  file(WRITE "${root}/${name}.sv" "module t; bit clk; always #1 clk=!clk; initial #7 $finish; assert property (@(negedge clk) s_eventually ${bounds} 1'b0); endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --timing
    --Mdir "${root}/${name}" "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
  if(NOT rc STREQUAL "0")
    message(FATAL_ERROR "${name} build ${rc} ${err}")
  endif()
endforeach()
execute_process(COMMAND "${root}/bounded/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
string(REGEX MATCHALL "\\[6\\] %Error: bounded.sv:1: Assertion failed" failures "${out}${err}")
list(LENGTH failures count)
if(NOT rc STREQUAL "1" OR NOT count EQUAL 3)
  message(FATAL_ERROR "bounded failure ${rc} [${out}${err}]")
endif()
execute_process(COMMAND "${root}/unresolved/Vt${EXT}" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 30)
string(REGEX MATCHALL "VSIM_SVA_UNFINISHED" failures "${err}")
list(LENGTH failures count)
if(NOT rc STREQUAL "1" OR NOT count EQUAL 3)
  message(FATAL_ERROR "default failure ${rc} [${err}]")
endif()
