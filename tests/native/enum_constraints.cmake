# VSIM-M10-QUAL-139. Exercise the value set, type owner and frozen state
# separately. A correct solution needs no sampling retries for sparse enums.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/enum.sv" [=[
typedef enum bit [7:0] { FIRST=3, SECOND=41, THIRD=250 } color_t;
typedef enum int { BELOW=-7, ABOVE=20 } level_t;
class Base;
  rand color_t color;
  rand level_t level;
  rand bit [3:0] nonce;
  int posts;
  constraint k { color != SECOND; }
endclass
class Child extends Base;
  function void post_randomize(); posts++; endfunction
endclass
module t;
  Base a;
  Child c;
  int seen;
  int i;
  initial begin
    c=new; a=c; a.srandom(2238);
    seen=0;
    for(i=0;i<128;i++) begin
      if (!a.randomize()) $stop;
      if (a.color == FIRST) seen |= 1;
      else if (a.color == THIRD) seen |= 2;
      else $stop;
      if (a.level == BELOW) seen |= 4;
      else if (a.level == ABOVE) seen |= 8;
      else $stop;
    end
    if (seen!=15 || a.posts!=128) $stop;
    if (!a.randomize() with {color == THIRD; level == BELOW; nonce == 4'ha;}) $stop;
    if (a.color!=250 || a.level!=-7 || a.nonce!=10) $stop;
    if (a.randomize() with {color == SECOND; nonce == 4'h3;}) $stop;
    if (a.color!=250 || a.level!=-7 || a.nonce!=10 || a.posts!=129) $stop;
    a.color.rand_mode(0);
    if (a.randomize() with {color == FIRST;}) $stop;
    if (!a.randomize() with {color == THIRD; level != BELOW;}) $stop;
    if (a.color!=THIRD || a.level!=ABOVE || a.posts!=130) $stop;
    a.color.rand_mode(1);
    if (a.randomize() with {color == 8'h00;}) $stop;
    if (a.color!=THIRD || a.posts!=130) $stop;
    $display("enum draws ok");
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --Mdir "${root}/model"
  "${root}/enum.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "enum build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 120)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "enum draws ok\n")
  message(FATAL_ERROR "enum trace ${rc} [${out}]")
endif()

# Sequence-owned index draws bypass the ordinary scalar sampler.
file(WRITE "${root}/selection.sv" [=[
typedef enum bit [1:0] { LOW=1, HIGH=3 } slot_t;
class Readback;
  rand slot_t idx;
  rand bit [7:0] data[4];
  rand bit [7:0] value;
  constraint match_c { solve idx before value; value==data[idx]; }
endclass
module t;
  Readback c;
  int seen;
  initial begin
    c=new; c.srandom(2238);
    c.idx.rand_mode(0);
    if(!c.randomize() || c.idx!=0 || c.value!=c.data[0]) $stop;
    c.idx.rand_mode(1);
    seen=0;
    repeat(64) begin
      if(!c.randomize()) $stop;
      if(c.idx==LOW) seen |= 1;
      else if(c.idx==HIGH) seen |= 2;
      else $stop;
      if(c.value!=c.data[c.idx]) $stop;
    end
    if(seen!=3) $stop;
    $display("enum selection ok");
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --Mdir "${root}/selected"
  "${root}/selection.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "selection build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/selected/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 120)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "enum selection ok\n")
  message(FATAL_ERROR "selection trace ${rc} [${out}]")
endif()

function(reject name declarations body pattern)
  file(WRITE "${root}/${name}.sv" "${declarations} module t; C c; initial begin c=new; ${body} end endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --cc --top t --Mdir "${root}/${name}" "${root}/${name}.sv"
    RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 90)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "${pattern}" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missing enum rejection ${name} [${rc}] ${err}")
  endif()
endfunction()
reject(foreign "typedef enum int { A=1 } E; typedef enum int { B=1 } F; class C; rand E x; endclass"
  "c.randomize() with { x == B; };" "inline constraint requires")
reject(hidden "typedef enum int { A=1 } E; class C; rand E x; int A; endclass"
  "c.randomize() with { x == A; };" "inline constraint requires")
reject(parameter "typedef enum int { A=1, B=2 } E; class C; rand E x; localparam int A=2; endclass"
  "c.randomize() with { x == A; };" "inline constraint requires")
reject(unknown "typedef enum logic [3:0] { A=4'bxxxx } E; class C; rand E x; endclass"
  "c.randomize();" "VFE_UNSUPPORTED_RAND_ENUM")
reject(duplicate "typedef enum int { A=1, B=1 } E; class C; rand E x; endclass"
  "c.randomize();" "RAND_ENUM_VALUE")
file(WRITE "${root}/wide.sv" "typedef enum bit [40:0] { A=1, B=41'h10000000000 } E; class C; rand E x; endclass
module t; C c; int a, b; initial begin c=new; repeat (64) begin if (!c.randomize()) $stop;
  if (c.x==A) a++; else if (c.x==B) b++; else $stop; end
  if (a==0 || b==0) $stop; $display(\"wide enum ok\"); $finish; end endmodule\n")
execute_process(COMMAND "${CC_MODEL}" --binary --top t --Mdir "${root}/wide" "${root}/wide.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "wide enum build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/wide/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 120)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "wide enum ok\n")
  message(FATAL_ERROR "wide enum trace ${rc} [${out}]")
endif()
