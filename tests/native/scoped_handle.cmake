# A scope is not a class instance. A handle stored inside the scope
# still has identity, constructor arguments and checked instance access.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/probe.sv" [=[
class C;
  int value;
  int q[$];
  function new(int x);
    value = x;
    q.push_back(x);
    q.push_back(x+1);
  endfunction
  function int read(); return value; endfunction
endclass
module t;
  C item, saved;
  if (1) begin : left_side
    C item;
  end
  if (1) begin : right_side
    C item;
  end
  initial begin
    item = new(3);
    left_side.item = new(11);
    right_side.item = new(23);
    saved = left_side.item;
    left_side.item.value = 17;
    $display("%0d %0d %0d", item.value, saved.read(), right_side.item.value);
    $display("%0d %0d", left_side.item.q.size(), right_side.item.q[1]);
    left_side.item = right_side.item;
    if (left_side.item != right_side.item || saved == left_side.item) $stop;
    $display("%0d %0d", left_side.item.read(), saved.value);
    left_side.item = null;
    $display("%0d", left_side.item.value);
    $display("unreachable");
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --top t --Mdir "${root}/model"
  "${root}/probe.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "compile ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vt${EXT}" RESULT_VARIABLE rc
  OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "1" OR NOT out STREQUAL "3 17 23\n2 24\n23 17\n"
   OR NOT err MATCHES "probe.sv:[0-9]+: Null pointer dereferenced")
  message(FATAL_ERROR "scoped class ${rc} [${out}] [${err}]")
endif()

# Sharing across module and indexed generate scopes must retain the
# referenced object, not copy fields or alias another generate index.
file(WRITE "${root}/idx.sv" [=[
class C;
 int x;
 function new(int n); x=n; endfunction
endclass
module child; C h; endmodule
module t;
 child u();
 for (genvar i=0; i<3; ++i) begin : g
   C h;
 end
 initial begin
   g[0].h=new(10);
   g[2].h=new(22);
   u.h=g[0].h;
   u.h.x=44;
   $display("%0d %0d %0d",g[0].h.x,g[2].h.x,u.h.x);
 end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --top t --Mdir "${root}/idx"
  "${root}/idx.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "indexed compile ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/idx/Vt${EXT}" RESULT_VARIABLE rc
  OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "44 22 44\n" OR NOT err STREQUAL "")
  message(FATAL_ERROR "indexed class ${rc} [${out}] [${err}]")
endif()

# Unrelated handles must be rejected before native compilation.
file(WRITE "${root}/bad.sv" [=[
class C; endclass
class D; endclass
module t;
  D other;
  if (1) begin : g
    C item;
  end
  initial other = g.item;
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --cc --top t --Mdir "${root}/bad"
  "${root}/bad.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*bad.sv:8:[0-9]+ incompatible hierarchical class handle conversion"
   OR EXISTS "${root}/bad/Vt.h")
  message(FATAL_ERROR "incompatible handle ${rc} [${err}]")
endif()
