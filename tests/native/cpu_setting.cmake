# The --cpu setting and VELOSIM_CPU reach the C++ compiler, and both kinds of model give the same results.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/t.sv" [=[module t;
  logic [199:0] a, b; logic [15:0] v [32]; logic [31:0] sum; real tenth, ten;
  initial begin
    a = {200{1'b1}} >> 7; b = 200'h1234_5678_9abc_def0_0fed_cba9 << 71; sum = 0;
    foreach (v[i]) v[i] = 16'(i * 7919);
    foreach (v[i]) sum += v[i] * v[31 - i];
    // 0.1 * 10.0 rounds to 1. One rounding for both operators would leave 5.55e-17.
    tenth = $itor(v[1] - 7918) / 10.0; ten = $itor(v[1] - 7909);
    $display("%h %h %h %b %0d %g", a & b, a ^ b, ~(a | b), a == b, sum, tenth * ten - 1.0);
    $finish;
  end
endmodule
]=])
# These refuse to compile when AVX2 is missing or present. Other processors have neither macro.
file(WRITE "${root}/avx2.cpp" "#if (defined(__x86_64__) || defined(_M_X64)) && !defined(__AVX2__)\n#error AVX2 is off\n#endif\n")
file(WRITE "${root}/plain.cpp" "#if defined(__AVX2__)\n#error AVX2 is on\n#endif\n")

function(build id expected)
  cmake_parse_arguments(PARSE_ARGV 2 B "" "ENV" "ARGS")
  execute_process(COMMAND "${CMAKE_COMMAND}" -E env "VELOSIM_CPU=${B_ENV}" "${CC_MODEL}" --binary --top t --prefix Vprobe
    --Mdir "${root}/${id}" ${B_ARGS} "${root}/t.sv" RESULT_VARIABLE result ERROR_VARIABLE err OUTPUT_QUIET TIMEOUT 1200)
  if(NOT result STREQUAL "${expected}")
    message(FATAL_ERROR "${id}: expected exit ${expected}, got ${result}: ${err}")
  endif()
  set(err "${err}" PARENT_SCOPE)
endfunction()
function(run id)
  execute_process(COMMAND "${root}/${id}/Vprobe${EXT}" RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 120)
  if(NOT result STREQUAL "0" OR NOT err STREQUAL "" OR NOT out MATCHES "^[0-9a-f]+ [0-9a-f]+ [0-9a-f]+ 0 [0-9]+ 0\n$")
    message(FATAL_ERROR "${id}: ${result} [${out}] [${err}]")
  endif()
  set(out "${out}" PARENT_SCOPE)
endfunction()

build(portable 0 ARGS --cpu portable "${root}/plain.cpp")
run(portable)
set(plain "${out}")
build(native 0 ENV portable ARGS --cpu=native) # The option wins over the variable.
run(native)
if(NOT out STREQUAL plain)
  message(FATAL_ERROR "native and portable models differ: [${out}] [${plain}]")
endif()
build(variable 0 ENV portable ARGS "${root}/plain.cpp")
if(CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
  build(named 0 ENV x86-64-v3 ARGS "${root}/avx2.cpp") # Built but not run: this machine may lack AVX2.
endif()
foreach(bad "x;y" "-O0" "a b" "$HOME" "")
  build(refused 2 ARGS "--cpu=${bad}")
  if(NOT err MATCHES "unsupported --cpu")
    message(FATAL_ERROR "'${bad}' was not refused by name: ${err}")
  endif()
endforeach()
file(REMOVE_RECURSE "${root}")
