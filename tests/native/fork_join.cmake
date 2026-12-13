# Each branch starts at the parent's entry deadline. The longest path
# includes a zero-delay continuation and the parent resumes before NBA.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/fork.sv" [=[
module t;
  int a, b, c;
  initial begin
    #2;
    fork
      begin #1 a = 2; #3 b = a + 1; #0 c <= 7; end
      #2 a = 5;
    join
    $display("%0d %0d %0d %0d", $time, a, b, c);
    #1 $display("%0d %0d", $time, c);
    #1 $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --timing --top t --Mdir "${root}/model"
  "${root}/fork.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "fork build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 10)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "6 5 6 0\n7 7\n")
  message(FATAL_ERROR "fork trace ${rc} [${out}]")
endif()

# Never interpret a different barrier or dynamic control as a plain join.
function(reject name body)
  file(WRITE "${root}/${name}.sv" "module t; bit a; initial begin ${body} end endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --cc --verilator-compat --timing --top t
    --Mdir "${root}/${name}" "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*${name}.sv:" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missed ${name} ${rc} ${err}")
  endif()
endfunction()
reject(any "fork #1 a=1; #2 a=0; join_any")
reject(detached "fork #1 a=1; join_none disable fork;")
reject(nested "fork begin @(posedge a) a=0; end join")
reject(dynamic "fork #(a) a=1; join")
