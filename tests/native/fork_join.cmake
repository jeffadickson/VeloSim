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
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --timing --top t --Mdir "${root}/model"
  "${root}/fork.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "fork build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 30)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "6 5 6 0\n7 7\n")
  message(FATAL_ERROR "fork trace ${rc} [${out}]")
endif()

# Never interpret a different barrier or dynamic control as a plain join.
function(reject name body)
  file(WRITE "${root}/${name}.sv" "module t; bit a; initial begin ${body} end endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --timing --top t
    --Mdir "${root}/${name}" "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*${name}.sv:" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missed ${name} ${rc} ${err}")
  endif()
endfunction()
reject(any "fork #1 a=1; #2 a=0; join_any")
reject(detached "fork #1 a=1; join_none disable fork;")
reject(nested "fork begin @(posedge a) a=0; end join")
reject(dynamic "fork #(a) a=1; join")

# Detached children start only at the next parent suspension. A subsequent
# wait fork must still account for a child launched before the first delay.
file(WRITE "${root}/detach.sv" [=[
module t;
  int x, y;
  initial begin
    fork
      begin x = 2; #4 x = 9; end
    join_none
    x = 1;
    $display("%0d %0d", $time, x);
    #1 $display("%0d %0d", $time, x);
    fork #2 y = 7; join_none
    wait fork;
    $display("%0d %0d %0d", $time, x, y);
    #1 $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --timing --top t --Mdir "${root}/detach"
  "${root}/detach.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "detached build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/detach/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 30)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "0 1\n1 2\n4 9 7\n")
  message(FATAL_ERROR "detached trace ${rc} [${out}]")
endif()

# Vary which child finishes last, including ties and a child that
# finishes before its sibling is launched. Use absolute arithmetic as
# the independent oracle for a sequence of barriers.
set(seed 2238)
set(now 0)
set(expected "")
set(source "module t; int x, y; initial begin\n")
foreach(i RANGE 1 32)
  foreach(param IN ITEMS a b gap)
    math(EXPR seed "(1664525 * ${seed} + 1013904223) & 0xffffffff")
    math(EXPR ${param} "1 + ((${seed} >> 16) % 9)")
  endforeach()
  string(APPEND source "fork #${a} x = ${i}; join_none\n#${gap};\nfork #${b} y = ${i}; join_none\nwait fork;\n"
    "$display(\"%0d %0d %0d\", $time, x, y);\n")
  math(EXPR second "${gap} + ${b}")
  if(a GREATER second)
    math(EXPR now "${now} + ${a}")
  else()
    math(EXPR now "${now} + ${second}")
  endif()
  string(APPEND expected "${now} ${i} ${i}\n")
endforeach()
file(WRITE "${root}/barriers.sv" "${source}#1 $finish; end endmodule\n")
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --timing --top t --Mdir "${root}/barriers"
  "${root}/barriers.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "barriers build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/barriers/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 30)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected)
  message(FATAL_ERROR "barriers seed 2238 ${rc} [${out}] expected [${expected}]")
endif()

# Two overlapping activations share module storage, never a continuation.
file(WRITE "${root}/calls.sv" [=[
module t;
 int n;
 task leaf;
   #2 n=n+1;
   #1 $display("leaf %0d %0d",$time,n);
 endtask
 task branch;
   #1 leaf();
   #1 $display("branch %0d",$time);
 endtask
 initial begin
   fork
     branch();
     #3 begin branch(); end
   join
   $display("join %0d %0d",$time,n);
   #1 $finish;
 end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --timing --top t --Mdir "${root}/calls"
  "${root}/calls.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 300)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "task build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/calls/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 30)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "leaf 4 1\nbranch 5\nleaf 7 2\nbranch 8\njoin 8 2\n")
  message(FATAL_ERROR "task trace ${rc} [${out}]")
endif()
foreach(name IN ITEMS recursive parameterized)
  if(name STREQUAL "recursive")
    set(decl "task automatic run; #1 run(); endtask")
    set(call "run()")
  else()
    set(decl "task run(input int x); #1 $display(x); endtask")
    set(call "run(1)")
  endif()
  file(WRITE "${root}/${name}.sv" "module t; ${decl} initial ${call}; endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --timing --top t
    --Mdir "${root}/${name}" "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 60)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missed ${name} ${rc} ${err}")
  endif()
endforeach()
