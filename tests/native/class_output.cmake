# Compare against Verilator 5.050 with explicit and inherited output
# directions. The parent replaces the handle twice, the child once.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
foreach(kind IN ITEMS inherited explicit)
  set(direction "")
  if(kind STREQUAL "explicit")
    set(direction "output")
  endif()
  set(source [=[
class C;
 int v;
 function new(int a); v=a; endfunction
endclass
module child(input bit sel, output logic val, @direction@ C c);
 initial begin #4 c=new(9); end
 always_comb val = sel ? (c.v==5) : 0;
endmodule
module t;
 bit sel;
 wire val;
 C c;
 child d(sel,val,c);
 initial begin
  c=new(5);
  #1 sel=1;
  #1 $display("%0d", val);
  c=new(7); #1 $display("%0d",val);
  #2 $display("%0d",c.v);
  $finish;
 end
endmodule
]=])
  string(CONFIGURE "${source}" fixture @ONLY)
  file(WRITE "${root}/${kind}.sv" "${fixture}")
  execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --timing
    --Mdir "${root}/${kind}" "${root}/${kind}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
  if(NOT rc STREQUAL "0")
    message(FATAL_ERROR "port build ${rc} ${err}")
  endif()
  execute_process(COMMAND "${root}/${kind}/Vt${EXT}" RESULT_VARIABLE rc ERROR_VARIABLE err OUTPUT_VARIABLE out TIMEOUT 10)
  if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "1\n0\n9\n")
    message(FATAL_ERROR "${kind} ${rc} [${out}] [${err}]")
  endif()
endforeach()
