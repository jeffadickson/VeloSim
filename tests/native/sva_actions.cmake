# Drive each edge twice so repeated eval cannot double-count an action.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/action.sv" [=[
module t(input bit clk, input bit ok, input bit reset,
         output int passes, failures, sampled, observed, other);
  int pass_count;
  assign passes = pass_count;
  assert property (@(posedge clk) disable iff (reset) ok)
    pass_count <= pass_count + 1;
  else
    failures <= failures + 1;
`ifdef DESIGN
  always @(posedge clk) sampled <= failures;
  always @(posedge clk) other <= other + 1;
  // The property samples old state, but its action sees the design NBA.
  assert property (@(posedge clk) other < 1000) observed <= other;
`endif
endmodule
]=])
file(WRITE "${root}/host.cpp" [=[
#include "Vt.h"
#include <cstdio>
int main(int argc, char**) {
    VerilatedContext ctx;
    Vt model(&ctx);
    unsigned p = 0, f = 0;
    for (unsigned i = 0; i < 100; ++i) {
        model.clk = 0;
        model.ok = i % 4 == 1 || i % 4 == 3;
        model.reset = i % 4 == 0;
        model.eval();
        const unsigned before = f;
        if (!model.reset) model.ok ? ++p : ++f;
        model.clk = 1;
        for (int repeat = 0; repeat < 2; ++repeat) {
            model.eval();
            if (ctx.gotError() || ctx.gotFinish() || model.passes != p || model.failures != f ||
                (model.other && (model.other != i+1 || model.observed != i+1 || model.sampled != before))) {
                std::fprintf(stderr, "edge %u got %u %u %u %u %u\n", i, unsigned(model.passes),
                  unsigned(model.failures), unsigned(model.sampled), unsigned(model.observed), unsigned(model.other));
                return 1;
            }
        }
    }
    if (model.other != (argc == 2 ? 100u : 0u)) return 2;
    model.final();
}
]=])
foreach(case IN ITEMS standalone design workers)
  set(flags "")
  set(arg "")
  if(NOT case STREQUAL "standalone")
    set(flags +define+DESIGN)
    set(arg design)
  endif()
  if(case STREQUAL "workers")
    list(APPEND flags --threads 2)
  endif()
  set(dir "${root}/${case}")
  file(MAKE_DIRECTORY "${dir}")
  execute_process(COMMAND "${CC_MODEL}" --cc --verilator-compat --exe --build -O3 --assert
    ${flags} --top t --Mdir "${dir}" "${root}/action.sv" "${root}/host.cpp"
    RESULT_VARIABLE result TIMEOUT 120)
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "${case} assertion action build failed")
  endif()
  if(case STREQUAL "workers")
    file(READ "${dir}/Vt.h" generated)
    if(NOT generated MATCHES "run_bucket")
      message(FATAL_ERROR "worker model required for cross-partition visibility")
    endif()
  endif()
  execute_process(COMMAND "${dir}/Vt${EXT}" ${arg} RESULT_VARIABLE result TIMEOUT 10)
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "${case} assertion action mismatch ${result}")
  endif()
endforeach()
