# Exercise the property chain in live code. Reading a static member
# through a null handle is legal. Inheritance shares only the base slot.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/chain.sv" [=[
package p;
  class A; endclass
  class B; endclass
  class Cell;
    int value;
    function new(int v); value = v; endfunction
  endclass
  class Root #(type Key=A);
    typedef Root#(Key) self_t;
    static self_t owner;
    static Cell item;
  endclass
  class Bank #(type Key=A, type Extra=B) extends Root#(Key);
    static function int get();
      Cell c;
      c = Bank#(Key, Extra)::owner.item;
      return c.value;
    endfunction
  endclass
endpackage
module t;
 import p::*;
 initial begin
   Root#(A)::item = new(12);
   Root#(B)::item = new(27);
   $display("%0d", Bank#(A, B)::get());
   $display("%0d", Bank#(B, A)::get());
   Bank#(A, A)::item = new(45);
   $display("%0d", Bank#(A, B)::get());
   $display("%0d", Bank#(B, A)::get());
 end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --top t --Mdir "${root}/chain"
  "${root}/chain.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "type specialization build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/chain/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 120)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "12\n27\n45\n27\n" OR NOT err STREQUAL "")
  message(FATAL_ERROR "static handle chain ${rc} [${out}] [${err}]")
endif()

# The static counter, queue and explicit local belong to one model and
# one parameter value. All three must survive between method calls.
file(WRITE "${root}/banks.sv" [=[
class Bank #(int N=1);
  static int count = 2;
  static int items[$];
  static function int inc();
    int fresh = 3;
    static int saved = 4;
    fresh++;
    saved++;
    count++;
    items.push_back(count);
    return 100000*N + 1000*count + 100*items.size() + 10*saved + fresh;
  endfunction
endclass
module t(input bit clk, choose, output int result);
  always @(posedge clk) begin
    if (choose) result = Bank#(.N(2))::inc();
    else result = Bank#(1)::inc();
  end
endmodule
]=])
file(WRITE "${root}/banks.cpp" [=[
#include "Vbanks.h"
#include <random>
#include <cstdio>
int main() {
    std::mt19937 rng(6901);
    VerilatedContext ctx;
    Vbanks first(&ctx), second(&ctx);
    unsigned visits[2][2]{};
    for (auto* m : {&first, &second}) { m->clk = 0; m->eval(); }
    for (unsigned i = 0; i < 4096; ++i) {
        const auto model = rng() % 2, bank = rng() % 2;
        auto& m = model ? second : first;
        m.choose = bank;
        m.clk = 1; m.eval();
        const unsigned expected = 100000*(bank+1) + 2044 + 1110*++visits[model][bank];
        if (ctx.gotError() || m.result != expected) {
            std::fprintf(stderr, "step %u expected %u got %u\n", i, expected, unsigned(m.result));
            return 1;
        }
        m.clk = 0; m.eval();
    }
}
]=])
execute_process(COMMAND "${CC_MODEL}" --cc --verilator-compat --exe --build --top t
  --prefix Vbanks --Mdir "${root}/banks" "${root}/banks.sv" "${root}/banks.cpp"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "bank build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/banks/Vbanks${EXT}" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "bank isolation ${rc} ${err}")
endif()

# A class scope cannot supply an instance receiver.
file(WRITE "${root}/bad.sv" "class C; int x; endclass\nmodule t; initial C::x=4; endmodule\n")
execute_process(COMMAND "${CC_MODEL}" --cc --top t --Mdir "${root}/bad" "${root}/bad.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 300)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VFE_STATIC_TYPE .*bad.sv:1 instance property requires an object"
   OR EXISTS "${root}/bad/Vt.h")
  message(FATAL_ERROR "instance property ${rc} ${err}")
endif()
