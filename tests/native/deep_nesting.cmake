# Code generators and compilers follow nested code by recursion. The deepest nesting that the front end accepts must not
# depend on the stack that velosim_cc starts with: here 512 KB, where the system can set that.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
set(ENV{VELOSIM_CACHE} "${OUT}/cache")
set(command "${CC_MODEL}")
# Clang for Windows has a stack of 10 MB, which no option changes. It gets a bracket limit of 744, as on a system where the
# stack can't grow.
set(roomy OFF)
if(UNIX)
  execute_process(COMMAND sh -c "ulimit -H -s" OUTPUT_VARIABLE most OUTPUT_STRIP_TRAILING_WHITESPACE)
  if(most STREQUAL "unlimited" OR most GREATER 65000)
    set(roomy ON)
  endif()
  # Only the soft limit, so that velosim_cc can give the C++ compiler more.
  set(command sh -c "ulimit -S -s 512 && exec \"$@\"" sh "${CC_MODEL}")
endif()

# The limit of Windows, for the cases that must compile there. Clang on Linux and Mac would accept deeper code.
set(windows_limit -CFLAGS -fbracket-depth=744)

# nest(<name> <levels> <result> <what the model computes from a = 5 and b = 2> [<option>...])
function(nest name levels expected body)
  file(WRITE "${root}/${name}.sv" "module t;\nlogic [31:0] a = 1, b = 2, y;\n${body}\n"
    "initial begin #1 a = 5; #1 $display(\"y=%0d\", y); $finish; end\nendmodule\n")
  execute_process(COMMAND ${command} --binary --top t --prefix Vdeep -O0 ${ARGN} --Mdir "${root}/${name}" "${root}/${name}.sv"
    RESULT_VARIABLE result OUTPUT_QUIET ERROR_VARIABLE err TIMEOUT 600)
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "${levels} levels of ${name}: velosim_cc ended with ${result}\n${err}")
  endif()
  execute_process(COMMAND "${root}/${name}/Vdeep${EXT}" RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 60)
  string(STRIP "${out}" out)
  if(NOT result STREQUAL "0" OR NOT out STREQUAL "y=${expected}")
    message(FATAL_ERROR "${levels} levels of ${name}: expected y=${expected}, got ${result} ${out} ${err}")
  endif()
endfunction()

set(depths 700)
if(roomy)
  list(APPEND depths 1000)
endif()
foreach(n IN LISTS depths)
  set(text "")
  foreach(i RANGE 1 ${n})
    string(APPEND text "if (a == 32'd${i}) y = b + 32'd${i}; else ")
  endforeach()
  nest(branches ${n} 7 "always_comb ${text} y = 0;")
endforeach()

string(REPEAT "if (a != 0) begin y = y + 1; " 480 open)
string(REPEAT "end " 480 shut)
nest(blocks 480 480 "always_comb begin y = 0; ${open} ${shut} end" ${windows_limit})

string(REPEAT "~(" 480 open)
string(REPEAT ")" 480 shut)
nest(parentheses 480 5 "assign y = ${open} a ${shut};" ${windows_limit})

# Each pair of operators is one level.
set(pairs 700)
if(roomy)
  set(pairs 5500)
endif()
string(REPEAT " ^ b + 1" ${pairs} text)
nest(operators ${pairs} 5 "assign y = a ${text};")
file(REMOVE_RECURSE "${root}")
