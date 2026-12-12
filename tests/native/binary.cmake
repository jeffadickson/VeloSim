# VSIM-M10-COMPAT-001. Inspect artifacts and process behavior separately.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
function(build_model id source)
  file(WRITE "${root}/${id}.sv" "module t; ${source} endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --binary --top t --prefix Vprobe -O3
    --Mdir "${root}/${id}" ${ARGN} "${root}/${id}.sv"
    RESULT_VARIABLE result ERROR_VARIABLE err TIMEOUT 90)
  if(NOT result STREQUAL "0" OR NOT EXISTS "${root}/${id}/Vprobe${EXT}")
    message(FATAL_ERROR "${id} did not build a binary: ${result} ${err}")
  endif()
endfunction()

function(run_model id exit_code expected)
  execute_process(COMMAND "${root}/${id}/Vprobe${EXT}" ${ARGN} TIMEOUT 5
    RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT result STREQUAL "${exit_code}" OR NOT out STREQUAL "${expected}" OR NOT err STREQUAL "")
    message(FATAL_ERROR "${id} unexpected result: ${result} [${out}] [${err}]")
  endif()
endfunction()

build_model(timed [=[initial begin
  if (!$test$plusargs("run")) $fatal;
  #2 $display("time=%0d", $time);
  $finish;
end
final $display("final");]=])
run_model(timed 0 "time=2\nfinal\n" +run)
set(checks [=[initial begin
  $assertoff;
  assert (1) $display("disabled pass");
  assert (0) else $display("disabled fail");
  $asserton;
  assert (0);
  $display("after");
  $finish;
end]=])
build_model(checks "${checks}" --assert)
run_model(checks 1 "%Error: Assertion failed\n")
build_model(disabled "${checks}" --no-assert)
run_model(disabled 0 "after\n")
execute_process(COMMAND "${CC_MODEL}" --main --top t --Mdir "${root}/emit" "${root}/timed.sv"
  RESULT_VARIABLE result TIMEOUT 10)
if(NOT result STREQUAL "0" OR NOT EXISTS "${root}/emit/Vt__main.cpp" OR EXISTS "${root}/emit/Vt${EXT}")
  message(FATAL_ERROR "--main must emit source only")
endif()
