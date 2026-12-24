# velosim_cc compiles a model as several files with a precompiled runtime. The program must behave as the one that is
# compiled from a single file, and mistakes in the user's C++ must still be reported.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
set(ENV{VELOSIM_CACHE} "${root}/cache")
file(WRITE "${root}/t.sv" [=[
module t;
  typedef struct { int unsigned n; string s; } item_t;
  logic clk = 0;
  logic [99:0] wide = 1;
  int sum = 0;
  item_t items[$];
  int by_name[string];
  always #5 clk = ~clk;
  always @(posedge clk) begin
    wide <= {wide[98:0], wide[99] ^ wide[36]};
    sum <= sum + int'(wide[31:0]);
    items.push_back('{sum, $sformatf("i%0d", items.size())});
    by_name[$sformatf("k%0d", items.size() % 3)]++;
  end
  function automatic int fib(int n); return n < 2 ? n : fib(n - 1) + fib(n - 2); endfunction
  string arg;
  initial if ($value$plusargs("word=%s", arg)) $display("word %s", arg);
  always @(negedge clk) if (items.size() == 40) begin
    $display("%h %0d %0d %p", wide, sum, fib(10), by_name);
    $display("%0t %0d %0.3f", $time, items.size(), 1.5);
    $finish;
  end
endmodule
]=])
function(build id result_var error_var)
  execute_process(COMMAND "${CC_MODEL}" --binary --top t --prefix Vprobe -O1 --Mdir "${root}/${id}" ${ARGN} "${root}/t.sv"
    RESULT_VARIABLE result ERROR_VARIABLE err OUTPUT_QUIET TIMEOUT 600)
  set(${result_var} "${result}" PARENT_SCOPE)
  set(${error_var} "${err}" PARENT_SCOPE)
endfunction()
function(run id out_var)
  execute_process(COMMAND "${root}/${id}/Vprobe${EXT}" +word=hello RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 60)
  if(NOT result STREQUAL "0" OR NOT err STREQUAL "")
    message(FATAL_ERROR "${id} failed: ${result} [${out}] [${err}]")
  endif()
  set(${out_var} "${out}" PARENT_SCOPE)
endfunction()

build(one result err --single-file)
if(NOT result STREQUAL "0" OR EXISTS "${root}/one/Vprobe.pieces")
  message(FATAL_ERROR "single file: ${result} ${err}")
endif()
run(one expected)
if(NOT expected MATCHES "word hello")
  message(FATAL_ERROR "unexpected output: ${expected}")
endif()
foreach(id first second)  # The second one uses the runtime that the first one compiled.
  build(${id} result err)
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "${id}: ${result} ${err}")
  endif()
  run(${id} out)
  if(NOT out STREQUAL expected)
    message(FATAL_ERROR "${id} differs: [${out}] [${expected}]")
  endif()
  if(err MATCHES "building as one file, (.*)" AND NOT err MATCHES "the compiler isn't clang")
    message(FATAL_ERROR "${id} was not divided: ${CMAKE_MATCH_1}")
  endif()
endforeach()
# A mistake has to be reported by the plain command.
build(bad result err -CFLAGS -DVerilatedContext=1)
if(result STREQUAL "0" OR EXISTS "${root}/bad/Vprobe${EXT}" OR NOT err MATCHES "error:")
  message(FATAL_ERROR "bad options: ${result} ${err}")
endif()
file(REMOVE_RECURSE "${root}")
