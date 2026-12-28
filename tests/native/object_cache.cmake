# Builds share compiled objects through VELOSIM_CACHE. Everything that can change an object has to lead to a new one,
# because an old object would be a wrong simulation.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}/include" "${root}/other")
set(ENV{VELOSIM_CACHE} "${root}/cache")
set(ENV{VELOSIM_BUILD_TIMES} 1)
unset(ENV{VELOSIM_CACHE_SIZE})
unset(ENV{VELOSIM_SINGLE_FILE})
# A block that is large enough for a file of its own.
set(steps "")
foreach(i RANGE 1 60)
  string(APPEND steps "    x = {x[62:0], x[63]} ^ (x + 64'd${i}); if (x[${i}]) y = y + x[31:0]; else y = y ^ 32'd${i};\n")
endforeach()
function(design file first)
  file(WRITE "${root}/${file}" "module t;
  logic clk = 0; logic [63:0] x = ${first}; logic [31:0] y = 0; int n = 0;
  always #5 clk = ~clk;
  always @(posedge clk) begin
${steps}    n = n + 1;
    if (n == 20) begin $display(\"%h %h\", x, y); $finish; end
  end
endmodule
")
endfunction()
design(t.sv 1)
design(changed.sv 2)
file(WRITE "${root}/include/value.h" "#define VALUE 100\n")
file(WRITE "${root}/user.cpp" "#include \"value.h\"
#ifndef EXTRA
#define EXTRA 0
#endif
int extra(int a) { return a + VALUE + EXTRA; }
")
file(WRITE "${root}/main.cpp" "#include \"Vprobe.h\"
#include \"verilated.h\"
#include <cstdio>
#include <memory>
int extra(int);
int main(int argc, char** argv) {
  const auto context = std::make_unique<VerilatedContext>();
  context->commandArgs(argc, argv);
  const auto top = std::make_unique<Vprobe>(context.get());
  while (!context->gotFinish()) {
    top->eval();
    if (!top->eventsPending()) break;
    context->time(top->nextTimeSlot());
  }
  top->final();
  std::printf(\"extra %d\\n\", extra(20));
}
")
# Builds in the folder `id`. `hits` is the number of objects that come from the cache.
function(build id source hits_var out_var)
  execute_process(COMMAND "${CC_MODEL}" --cc --exe --build --timing --top t --prefix Vprobe -O1 --Mdir "${root}/${id}" -CFLAGS "-I${root}/include" ${ARGN}
    "${root}/${source}" "${root}/main.cpp" "${root}/user.cpp" RESULT_VARIABLE result ERROR_VARIABLE err OUTPUT_QUIET TIMEOUT 600)
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "${id}: ${result} ${err}")
  endif()
  if(err MATCHES "the compiler isn't clang")
    file(REMOVE_RECURSE "${root}")
    message(STATUS "skipped: only Clang builds use the cache")
    set(skipped TRUE PARENT_SCOPE)
    return()
  endif()
  if(err MATCHES "building as one file, ([^\n]*)")
    message(FATAL_ERROR "${id} was not divided: ${CMAKE_MATCH_1}")
  endif()
  set(hits 0)
  if(err MATCHES "([0-9]+) objects from the cache")
    set(hits ${CMAKE_MATCH_1})
  endif()
  execute_process(COMMAND "${root}/${id}/Vprobe${EXT}" RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 60)
  if(NOT result STREQUAL "0" OR NOT err STREQUAL "")
    message(FATAL_ERROR "${id} failed: ${result} [${out}] [${err}]")
  endif()
  message(STATUS "${id}: ${hits} from the cache")
  set(${hits_var} ${hits} PARENT_SCOPE)
  set(${out_var} "${out}" PARENT_SCOPE)
endfunction()
function(expect what)
  if(NOT (${ARGN}))
    message(FATAL_ERROR "${what}: ${hits} of ${all} from the cache, [${out}], first [${first}]")
  endif()
endfunction()

build(first t.sv hits first)
if(skipped)
  return()
endif()
set(out "${first}")
expect("an empty cache" hits EQUAL 0 AND first MATCHES " 120\n")
build(again t.sv all out)
set(hits ${all})
expect("the same model in another folder" all GREATER 2 AND out STREQUAL first)
math(EXPR all_but_one "${all} - 1")

build(design changed.sv hits out)
expect("a changed design" hits LESS all AND NOT out STREQUAL first)
set(changed "${out}")
file(WRITE "${root}/include/value.h" "#define VALUE 200\n")
build(header t.sv hits out)
expect("a header of the user" hits EQUAL all_but_one AND out MATCHES " 220\n")
file(WRITE "${root}/include/value.h" "#define VALUE 100\n")
build(define t.sv hits out -CFLAGS -DEXTRA=5)
expect("a definition" hits EQUAL 0 AND out MATCHES " 125\n")
build(option t.sv hits out -CFLAGS -fno-inline)
expect("an option" hits EQUAL 0 AND out STREQUAL first)

# A file that hides one that was found before
file(WRITE "${root}/other/value.h" "#define VALUE 300\n")
set(ENV{CPATH} "${root}/other")
build(environment t.sv hits out)
expect("a folder that comes later" out STREQUAL first)
unset(ENV{CPATH})
build(order t.sv hits out -CFLAGS "-iquote ${root}/other")
expect("a folder that comes first" hits EQUAL all_but_one AND out MATCHES " 320\n")

# A file that comes with an option, and one that replaces a header of the standard library
file(WRITE "${root}/before.h" "#define EXTRA 7\n")
build(include t.sv hits out -CFLAGS "-include ${root}/before.h")
expect("-include" out MATCHES " 127\n")
file(WRITE "${root}/before.h" "#define EXTRA 8\n")
build(include2 t.sv hits out -CFLAGS "-include ${root}/before.h")
expect("another text in the file of -include" hits EQUAL 0 AND out MATCHES " 128\n")

# Damaged entries
file(GLOB entries "${root}/cache/objects/*/*.obj")
foreach(entry ${entries})
  file(WRITE "${entry}" "velosim object 1\nnot an object")
endforeach()
build(damaged t.sv hits out)
expect("damaged entries" hits EQUAL 0 AND out STREQUAL first)
build(repaired t.sv hits out)
expect("repaired entries" hits EQUAL all AND out STREQUAL first)

# Off, and too small for anything
set(ENV{VELOSIM_CACHE_SIZE} 0)
build(off t.sv hits out)
expect("no cache" hits EQUAL 0 AND out STREQUAL first)
unset(ENV{VELOSIM_CACHE_SIZE})
build(back changed.sv hits out)
expect("back to the changed design" out STREQUAL changed)
file(REMOVE_RECURSE "${root}")
