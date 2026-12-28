# velosim_cc runs delays in loops, conditions and tasks with the scheduler, and names the option where a model can't have it.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/loops.sv" [=[
module t;
  int i; bit c;
  task automatic pause(int n); repeat (n) #1; endtask
  initial begin
    for (i = 0; i < 3; i++) begin #1 c = ~c; $display("%0d %0t", i, $time); end
    if (c) #1 $display("if %0t", $time);
    while (i > 0) begin #1 i--; end
    pause(4);
    fork #2 $display("two %0t", $time); #1 $display("one %0t", $time); join
    $display("end %0t", $time); $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary -O0 --top t --timescale 1ns/1ns --Mdir "${root}/model" "${root}/loops.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE text ERROR_VARIABLE err TIMEOUT 30)
string(REPLACE "\r" "" text "${text}")
if(NOT rc STREQUAL "0" OR NOT text STREQUAL "0 1\n1 2\n2 3\nif 4\none 12\ntwo 13\nend 13\n")
  message(FATAL_ERROR "result ${rc} [${text}] ${err}")
endif()

function(expect_note id note)
  execute_process(COMMAND "${CC_MODEL}" --top t --out "${root}/${id}" ${ARGN} "${root}/loops.sv"
    RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 60)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "procedural delay" OR (note AND NOT err MATCHES "works with ${note}[\r\n]") OR (NOT note AND err MATCHES "works with"))
    message(FATAL_ERROR "${id}: ${rc} ${err}")
  endif()
endfunction()
expect_note(plain "--verilator-compat")
expect_note(threads "--threads 1" --cc --threads 2)
expect_note(both "--verilator-compat and --threads 1" --threads 2)
expect_note(refused "" --no-timing)

# A delay beyond the range of the clock isn't cut off.
foreach(literal IN ITEMS "18446744073709.5516145ns" "18447s")
  file(WRITE "${root}/overflow.sv" "module t; initial #${literal} $finish; endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --cc --timescale 1ns/1fs --Mdir "${root}/bad-${literal}" "${root}/overflow.sv"
    RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 60)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "overflowing procedural delay")
    message(FATAL_ERROR "accepted overflow ${literal}: ${rc} ${err}")
  endif()
endforeach()
