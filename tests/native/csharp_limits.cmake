# VSIM-M10-QUAL-230. Exercise the C# CLI directly. A cached graph
# produced under the unrestricted policy must never hide a violation.
function(check_reduction_limit)
  set(dir "${work}/limits")
  file(MAKE_DIRECTORY "${dir}")
  managed_path(source "${dir}/bound.sv")
  managed_path(graph "${dir}/bound.uhdm")
  file(WRITE "${dir}/bound.sv" [=[class Bound;
  rand int data[9:6];
  constraint c { data.sum() with (item) < 1000; }
endclass
module t; Bound b; endmodule
]=])
  execute_process(COMMAND "${DOTNET}" "${cli_path}" --uhdm "${graph}" "${source}"
    TIMEOUT 300 COMMAND_ERROR_IS_FATAL ANY)
  file(SHA256 "${dir}/bound.uhdm" before)
  execute_process(COMMAND "${DOTNET}" "${cli_path}" --uhdm "${graph}" "${source}"
    --constraint-array-limit 3 TIMEOUT 300 RESULT_VARIABLE rc ERROR_VARIABLE diag)
  file(SHA256 "${dir}/bound.uhdm" after)
  if(NOT rc STREQUAL "1" OR NOT before STREQUAL after OR
     NOT diag MATCHES "%Warning-CONSTRAINTIGN: .*bound.sv:3:23: .*array size 4 exceeds --constraint-array-limit of 3")
    message(FATAL_ERROR "Wrong limit rejection or stale graph hit ${rc} ${diag}")
  endif()
  managed_path(fresh "${dir}/fresh.uhdm")
  foreach(bad IN ITEMS -1 2147483648 x)
    execute_process(COMMAND "${DOTNET}" "${cli_path}" --uhdm "${fresh}" "${source}"
      --constraint-array-limit "${bad}" TIMEOUT 300 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "1" OR NOT diag MATCHES "nonnegative array limit" OR EXISTS "${dir}/fresh.uhdm")
      message(FATAL_ERROR "Malformed limit accepted or misreported ${bad} ${diag}")
    endif()
  endforeach()
  execute_process(COMMAND "${DOTNET}" "${cli_path}" --uhdm "${fresh}" "${source}"
    --constraint-array-limit 4 TIMEOUT 300 COMMAND_ERROR_IS_FATAL ANY)
  if(NOT EXISTS "${dir}/fresh.uhdm")
    message(FATAL_ERROR "Missing graph at exact size boundary")
  endif()
  file(READ "${dir}/bound.sv" code)
  string(REPLACE " with (item)" "" code "${code}")
  file(WRITE "${dir}/plain.sv" "${code}")
  managed_path(plain "${dir}/plain.sv")
  managed_path(result "${dir}/plain.uhdm")
  execute_process(COMMAND "${DOTNET}" "${cli_path}" --uhdm "${result}" "${plain}"
    --constraint-array-limit 3 TIMEOUT 300 COMMAND_ERROR_IS_FATAL ANY)
  if(NOT EXISTS "${dir}/plain.uhdm")
    message(FATAL_ERROR "Plain reduction misclassified")
  endif()
  message(STATUS "C# reduction limits, stale cache, malformed arguments and plain sum verified")
endfunction()
check_reduction_limit()
