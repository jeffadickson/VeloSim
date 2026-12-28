# Compare every precision tick against an independent two-clock-phase
# calculation. No $time formatting or completion marker is part of the oracle.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/edge.sv" [=[
module t(output int count, seen, slow, captured, finished);
 bit clk;
 always #1 clk=~clk;
 always @(posedge clk) begin
   count <= count+1;
   #0.25;
   seen=count;
   #0.14 finished=count;
 end
 always @(posedge clk) begin
   slow++;
   #2.5 captured=count;
 end
endmodule
]=])
file(WRITE "${root}/host.cpp" [=[
#include "Vedge.h"
#include <algorithm>
#include <cstdio>
#include <random>
int main() {
    VerilatedContext ctx;
    Vedge model(&ctx);
    std::mt19937 rng(7401);
    // First rising edge at 10. A 25-tick delay misses every other edge.
    // Fast continuation stages run 3 and then 1 tick after their triggers.
    for (unsigned tick=0; tick<=4010; ++tick) {
        auto visits = [tick](unsigned first, unsigned period) {
            return tick < first ? 0u : 1u + (tick-first)/period;
        };
        const auto count = visits(10,20), seen = visits(13,20), done = visits(14,20);
        const auto slow = visits(10,40), captured = visits(35,40);
        const auto next = std::min({10+10*(tick/10),13+20*seen,14+20*done,35+40*captured});
        ctx.time(tick);
        for (unsigned i=0, n=1+rng()%4; i<n; ++i) {
            model.eval();
            if (ctx.gotError() || ctx.gotFinish() || !model.eventsPending() ||
                model.nextTimeSlot()!=next || model.count!=count || model.seen!=seen ||
                model.finished!=done || model.slow!=slow || model.captured!=2*captured) {
                std::fprintf(stderr, "tick %u next %llu expected %u values %u %u %u %u %u\n",
                    tick, (unsigned long long)model.nextTimeSlot(), next,
                    model.count, model.seen, model.finished, model.slow, model.captured);
                return 1;
            }
        }
    }
}
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --exe --build --top t --prefix Vedge
  --verilator-compat --timing --timescale 10ns/1ns --Mdir "${root}/edge" "${root}/edge.sv" "${root}/host.cpp"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "edge API build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/edge/Vedge${EXT}" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 30)
if(NOT rc STREQUAL "0" OR NOT err STREQUAL "")
  message(FATAL_ERROR "edge API result ${rc} [${err}]")
endif()

function(reject name delay)
  file(WRITE "${root}/${name}.sv" "module t; bit clk,q; always #1 clk=!clk; always @(posedge clk) #${delay} q=!q; endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --top t --timing --timescale 10ns/1ns
    --Mdir "${root}/${name}" "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*${name}.sv:1:.*edge delay" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missed ${name} ${rc} ${err}")
  endif()
endfunction()
reject(zero "0")
reject(subtick "0.049")
reject(variable "(q)")
reject(overflow "1844674407370955162")
reject(sentinel "1844674407370955161.5")
