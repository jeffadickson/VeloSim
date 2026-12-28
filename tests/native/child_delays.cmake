# A delayed child must retain its instance storage and converge through
# continuous ports before the parent resumes at a later precision tick.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/children.sv" [=[
module child #(parameter int V = 0) (output int q);
  initial begin
    q = 0;
    #1 q = V;
    #2 q = V + 1;
  end
endmodule
module t;
  wire [31:0] a, b;
  child #(.V(7)) x(a);
  child #(.V(13)) y(b);
  initial begin
    #2;
    $display("%0d %0d %0d", $time, a, b);
    #2;
    $display("%0d %0d %0d", $time, a, b);
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --top t --prefix Vprobe -O3
  --Mdir "${root}/model" "${root}/children.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "child build failed: ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vprobe${EXT}" RESULT_VARIABLE rc
  OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "2 7 13\n4 8 14\n" OR NOT err STREQUAL "")
  message(FATAL_ERROR "child trace: ${rc} [${out}] [${err}]")
endif()

# A child with a different unit cannot use the top's tick conversion.
file(WRITE "${root}/mixed.sv" [=[
module child;
  timeunit 10ns;
  initial #1 $finish;
endmodule
module t;
  timeunit 1ns;
  child x();
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --top t
  --Mdir "${root}/bad" "${root}/mixed.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 30)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*mixed.sv:.*mixed scope timescales")
  message(FATAL_ERROR "mixed timescale diagnostic: ${rc} ${err}")
endif()

# One-shot processes keep private scalar storage across both kinds of
# suspension. Shadowed declarations cannot alias siblings or the module.
file(WRITE "${root}/locals.sv" [=[
module t;
  int saved = 99;
  int hits = 0;
  bit clk;
  always #2 clk = !clk;
  function automatic int count();
    hits++;
    return 7;
  endfunction
  initial begin
    automatic int saved = count();
    #1 saved += 3;
    #2 $display("delay %0d %0d %0d",$time,saved,hits);
  end
  initial begin
    static int saved = 41;
    @(posedge clk);
    saved++;
    @(posedge clk);
    $display("edge %0d %0d",$time,saved);
  end
  initial begin
    #7 $display("outer %0d %0d",$time,saved);
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --timing --top t --Mdir "${root}/locals"
  "${root}/locals.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 300)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "local build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/locals/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 30)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "delay 3 10 1\nedge 6 42\nouter 7 99\n")
  message(FATAL_ERROR "local trace ${rc} [${out}]")
endif()
file(WRITE "${root}/stack.sv" "module t; initial begin automatic int d[int]; #1 d[1]=2; end endmodule\n")
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --timing --top t --Mdir "${root}/stack"
  "${root}/stack.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 60)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "delay across automatic map lifetime" OR EXISTS "${root}/stack/Vt.h")
  message(FATAL_ERROR "stack escape ${rc} ${err}")
endif()

# Seeded scope isolation. All sibling processes use the same lexical
# name, write at a common deadline, then read at distinct ticks.
set(seed 719)
set(source "module t; int x=123;\n")
set(expected "")
foreach(i RANGE 2 25)
  math(EXPR seed "(48271 * ${seed}) % 2147483647")
  math(EXPR value "${seed} % 10000")
  math(EXPR delta "${i} - 1")
  math(EXPR result "${value} + ${i}")
  string(APPEND source "initial begin automatic int x=${value}; #1 x+=${i}; #${delta} $display(\"%0d %0d\",$time,x); end\n")
  string(APPEND expected "${i} ${result}\n")
endforeach()
file(WRITE "${root}/siblings.sv" "${source}initial begin #26 if (x!=123) $stop; $finish; end endmodule\n")
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --timing --top t --Mdir "${root}/siblings"
  "${root}/siblings.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 300)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "sibling build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/siblings/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 30)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected)
  message(FATAL_ERROR "sibling seed 719 ${rc} [${out}] expected [${expected}]")
endif()
