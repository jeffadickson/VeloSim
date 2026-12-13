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
execute_process(COMMAND "${CC_MODEL}" --binary --top t --prefix Vprobe -O3
  --Mdir "${root}/model" "${root}/children.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "child build failed: ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vprobe${EXT}" RESULT_VARIABLE rc
  OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 5)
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
execute_process(COMMAND "${CC_MODEL}" --cc --verilator-compat --top t
  --Mdir "${root}/bad" "${root}/mixed.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 30)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*mixed.sv:.*mixed scope timescales")
  message(FATAL_ERROR "mixed timescale diagnostic: ${rc} ${err}")
endif()
