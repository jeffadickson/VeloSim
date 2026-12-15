# Compare frozen 4-bit fields against mathematical ranges. A mixed
# comparison zero-extends each operand at its original width.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/sized.sv" [=[
class Base;
  rand bit [7:0] x;
  rand bit signed [3:0] y;
  rand bit [31:0] z;
  constraint k { x <= 8'hf0; }
  int pres, posts;
endclass
class Child extends Base;
  function void pre_randomize(); pres++; endfunction
  function void post_randomize(); posts++; endfunction
endclass
module t;
  Base a;
  Child c;
  int i;
  int seen;
  initial begin
    c=new; a=c; a.srandom(2238);
    if(!a.randomize() with {x == 8'h3c; y == 3'sb111; z == 32'hffff_ffff;}) $stop;
    if(a.x!=60 || a.y!==4'hf || a.z!==32'hffff_ffff) $stop;
    if(a.randomize() with {x > 8'hf0;}) $stop;
    if(a.x!=60 || a.pres!=2 || a.posts!=1) $stop;
    a.y.rand_mode(0);
    for (i=0;i<16;i++) begin
      a.y=i;
      if (a.randomize() with {y < 5'd8;} != (i<8)) $stop;
      if (a.randomize() with {y >= 5'd8;} != (i>=8)) $stop;
      if (a.randomize() with {y == 3'sh7;} != (i==15)) $stop;
      if (a.randomize() with {y != 3'sh7;} != (i!=15)) $stop;
      if (a.randomize() with {y > 3'sh6;} != (i<8 || i==15)) $stop;
      if (a.randomize() with {y <= 3'sh6;} != (i>=8 && i<=14)) $stop;
      if (a.y[3:0] !== i[3:0]) $stop;
    end
    a.y.rand_mode(1);
    seen=0;
    repeat (128) begin
      if (!a.randomize() with { y >= 4'd6; y < 4'd10; x == 4'd19; }) $stop;
      if (a.x!=3 || a.y[3:0]<6 || a.y[3:0]>9) $stop;
      seen = seen | (1 << a.y[3:0]);
    end
    if (seen!=960) $stop;
    $display("typed draws ok");
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --Mdir "${root}/model"
  "${root}/sized.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "typed build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 120)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "typed draws ok\n")
  message(FATAL_ERROR "typed trace ${rc} [${out}]")
endif()
