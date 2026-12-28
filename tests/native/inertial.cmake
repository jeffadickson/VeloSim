# Compare against a stability window over the input history, independently
# of the generated event calendar. Due updates precede new inputs at a tick.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/pulse.sv" [=[
module t(input bit [3:0] d, output wire [3:0] a,b,c);
 wire [3:0] #3 n;
 wire [3:0] #2 cascade;
 assign n=d;
 assign #3 a=d;
 assign #3 cascade=d;
 assign b=n;
 assign c=cascade;
endmodule
]=])
file(WRITE "${root}/host.cpp" [=[
#include "Vpulse.h"
#include <cstdio>
#include <random>
#include <vector>
int main() {
    VerilatedContext ctx;
    Vpulse m(&ctx);
    std::mt19937 rng(7801);
    std::vector<unsigned> source, first;
    unsigned x=0, y=0, input=0;
    auto stable = [](const auto& history, unsigned interval, unsigned old) {
        if(history.size()<interval) return old;
        for(unsigned k=1;k<interval;++k)
            if(history[history.size()-1-k]!=history.back()) return old;
        return history.back();
    };
    for(unsigned t=0;t<5010;++t) {
        x=stable(source,3,x);
        y=stable(first,2,y);
        if(t<5000 && rng()%3==0) input=rng()%16;
        source.push_back(input);
        first.push_back(x);
        m.d=input;
        ctx.time(t);
        for(unsigned n=1+rng()%4;n;--n) {
            m.eval();
            if(ctx.gotError() || ctx.gotFinish() || m.a!=x || m.b!=x || m.c!=y ||
               (m.eventsPending() && m.nextTimeSlot()<=t)) {
                std::fprintf(stderr,"tick %u got %u %u %u expected %u %u %u\n",t,m.a,m.b,m.c,x,x,y);
                return 1;
            }
        }
    }
    return m.eventsPending() ? 2 : 0;
}
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --exe --build --top t --prefix Vpulse
  --verilator-compat --timing --Mdir "${root}/pulse" "${root}/pulse.sv" "${root}/host.cpp"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "pulse build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/pulse/Vpulse${EXT}" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 30)
if(NOT rc STREQUAL "0" OR NOT err STREQUAL "")
  message(FATAL_ERROR "pulse result ${rc} [${err}]")
endif()

function(reject name delay)
  file(WRITE "${root}/${name}.sv" "module t(input bit d, output wire a); assign #${delay} a=d; endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --top t --timing
    --Mdir "${root}/${name}" "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*${name}.sv:1:.*inertial delay" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missed ${name} ${rc} ${err}")
  endif()
endfunction()
reject(overflow "18446744073709551615")

# The delay can differ for rising and falling edges, or follow a signal.
file(WRITE "${root}/edges.sv" "module t(input bit d, input bit [2:0] n, output wire a, v); assign #(1,2) a=d; assign #n v=d; endmodule\n")
file(WRITE "${root}/edges.cpp" [=[
#include "Vedges.h"
int main() {
    VerilatedContext ctx;
    Vedges m(&ctx);
    m.n = 3;
    // Inputs change at 5 and 11. The variable delay drops to 1 at 11.
    for (int i = 0; i <= 16; i++) {
        ctx.time(i);
        if (i == 5) m.d = 1;
        if (i == 11) { m.d = 0; m.n = 1; }
        m.eval();
        if (i < 3) continue; // Initial propagation.
        if (m.a != (i >= 6 && i < 13)) return 10 + i;
        if (m.v != (i >= 8 && i < 12)) return 40 + i;
    }
    return ctx.gotError() ? 1 : 0;
}
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --exe --build --prefix Vedges --top t
  --verilator-compat --timing --Mdir "${root}/edges" "${root}/edges.sv" "${root}/edges.cpp"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "edge delay build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/edges/Vedges${EXT}" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 30)
if(NOT rc STREQUAL "0" OR NOT err STREQUAL "")
  message(FATAL_ERROR "edge delay result ${rc} [${err}]")
endif()

# A body that resumes at the exact finish time still completes the step, so
# no ready peer is left for the host guard to report. The count is 1 either way.
foreach(delay IN ITEMS 1 4)
  file(WRITE "${root}/peer.sv" "module t(output int seen);bit clk;always #2 clk=!clk;always @(posedge clk) if ($time==6) $finish;always @(posedge clk) #${delay} seen++;endmodule\n")
  file(WRITE "${root}/peer.cpp" [=[
#include "Vpeer.h"
int main() {
    VerilatedContext ctx;
    Vpeer m(&ctx);
    for(int i=0;i<=6;i++) { ctx.time(i); m.eval(); }
    if(!ctx.gotFinish() || ctx.gotError()) return 1;
    return m._startup_peer_pending ? 3 : (m.seen!=1);
}
]=])
  execute_process(COMMAND "${CC_MODEL}" --calendar --cc --exe --build --verilator-compat --timing --top t
    --prefix Vpeer --Mdir "${root}/peer${delay}" "${root}/peer.sv" "${root}/peer.cpp"
    RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
  if(NOT rc STREQUAL "0")
    message(FATAL_ERROR "peer build ${rc} ${err}")
  endif()
  execute_process(COMMAND "${root}/peer${delay}/Vpeer${EXT}" RESULT_VARIABLE rc TIMEOUT 30)
  if(NOT rc STREQUAL "0")
    message(FATAL_ERROR "peer readiness delay=${delay} result=${rc}")
  endif()
endforeach()

function(reject_net name mode source)
  file(WRITE "${root}/${name}.sv" "${source}\n")
  execute_process(COMMAND "${CC_MODEL}" --calendar --cc "${mode}" --top t --timing
    --Mdir "${root}/${name}" "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*${name}.sv:1:.*inertial" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missed ${name} ${rc} ${err}")
  endif()
endfunction()
reject_net(four --four-state "module t(input bit d,output wire a);assign #2 a=d;endmodule")
reject_net(fournet --four-state "module t;wire #3 n;assign n=1;endmodule")
reject_net(binding --verilator-compat "module child(output wire a);assign a=1;endmodule module t;wire #3 n;child c(n);endmodule")
