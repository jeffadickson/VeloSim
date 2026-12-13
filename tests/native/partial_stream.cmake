# Exhaust all input values for widths through 16. Use the same low bits
# across descending, ascending and displaced declarations.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
set(ports "module t(input bit [15:0] data")
set(body "")
set(checks "")
foreach(width RANGE 1 16)
  math(EXPR top "${width}-1")
  math(EXPR high "${width}+3")
  string(APPEND body "wire [${top}:0] x${width} = data; wire [0:${top}] a${width} = data; wire [${high}:4] b${width} = data;\n")
  foreach(slice RANGE 1 16)
    foreach(kind IN ITEMS x a b)
      set(name "y${kind}${width}_${slice}")
      string(APPEND ports ", output wire [${top}:0] ${name}")
      string(APPEND body "assign ${name} = {<<${slice}{${kind}${width}}};\n")
      string(APPEND checks "    check(m.${name}, value, ${width}, ${slice}, \"${name}\");\n")
    endforeach()
  endforeach()
endforeach()
file(WRITE "${root}/stream.sv" "${ports});\n${body}endmodule\n")
file(WRITE "${root}/stream.cpp" [=[
#include "Vstream.h"
#include <cstdio>
#include <cstdlib>
// Place each source bit independently at its destination. The short
// group starts at destination bit zero and is never padded.
static void check(unsigned got, unsigned x, int width, int slice, const char* name) {
    unsigned expected = 0;
    for (int bit = 0; bit < width; ++bit) {
        const int base = width - (bit / slice + 1) * slice;
        const int dest = (base < 0 ? 0 : base) + bit % slice;
        expected |= ((x >> bit) & 1u) << dest;
    }
    if (expected != got) {
        std::fprintf(stderr, "%s input %x expected %x got %x\n", name, x, expected, got);
        std::exit(1);
    }
}
int main() {
    VerilatedContext ctx;
    Vstream m(&ctx);
    for (unsigned value = 0; value < 65536; ++value) {
        m.data = value;
        m.eval();
]=])
file(APPEND "${root}/stream.cpp" "${checks}  }\n  return ctx.gotError();\n}\n")
execute_process(COMMAND "${CC_MODEL}" --cc --exe --build --top t --prefix Vstream
  --verilator-compat --Mdir "${root}/model" "${root}/stream.sv" "${root}/stream.cpp"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 180)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "stream build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vstream${EXT}" RESULT_VARIABLE rc TIMEOUT 30)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "stream mismatch ${rc}")
endif()
