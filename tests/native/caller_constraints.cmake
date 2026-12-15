# VSIM-M10-QUAL-140. A shared call site must see the current formal
# values, preserve disabled state and check restrictions before publishing.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/caller.sv" [=[
class Base;
  rand int x;
  rand bit [7:0] y;
  int posts;
  constraint low { y >= 3; }
  function void post_randomize(); posts++; endfunction
endclass
class Child extends Base;
  constraint high { y <= 200; }
endclass
class Driver;
  function int apply(Base p, int x, bit [7:0] y);
    return p.randomize() with { x == local::x; y == local::y; };
  endfunction
  function int both(Base p, int x, int other);
    return p.randomize() with { x == local::x; x == local::other; y == 8'h55; };
  endfunction
endclass
module t;
  Driver d;
  Base b;
  Child c;
  int i;
  initial begin
    d=new; c=new; b=c; b.srandom(2238);
    for(i=0; i<256; i++) begin
      if(i>=3 && i<=200) begin
        if(!d.apply(b, i-127, i[7:0])) $stop;
        if(b.x!=i-127 || b.y!=i || b.posts!=i-2) $stop;
      end else begin
        if(d.apply(b, i-127, i[7:0])) $stop;
        if(i<3 && (b.x!=0 || b.y!=0 || b.posts!=0)) $stop;
        if(i>200 && (b.x!=73 || b.y!=200 || b.posts!=198)) $stop;
      end
    end
    b.x.rand_mode(0);
    if(d.apply(b, -1, 100)) $stop;
    if(b.x!=73 || b.y!=200 || b.posts!=198) $stop;
    if(!d.apply(b, 73, 100)) $stop;
    if(b.x!=73 || b.y!=100 || b.posts!=199) $stop;
    b.x.rand_mode(1);
    if(d.both(b, 1, 2)) $stop;
    if(b.x!=73 || b.y!=100 || b.posts!=199) $stop;
    if(!d.both(b, -9, -9)) $stop;
    if(b.x!=-9 || b.y!=85 || b.posts!=200) $stop;
    $display("caller captures ok");
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --Mdir "${root}/model"
  "${root}/caller.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "caller build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 120)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "caller captures ok\n")
  message(FATAL_ERROR "caller trace ${rc} [${out}]")
endif()

function(reject name formal expression pattern)
  file(WRITE "${root}/${name}.sv" "class C; rand int x; endclass
class D; function int apply(C c, ${formal});
  return c.randomize() with {x == local::${expression};};
endfunction endclass module t; D d; C c; initial begin d=new; c=new; end endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --cc --verilator-compat --top t --Mdir "${root}/${name}"
    "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "${pattern}" OR NOT err MATCHES "\\.sv:3" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missing caller rejection ${name} [${rc}] ${err}")
  endif()
endfunction()
reject(missing "int x" "absent" "VFE_UNSUPPORTED_INLINE_CONSTRAINT")
reject(reference "ref int x" "x" "VFE_UNSUPPORTED_INLINE_CONSTRAINT")
reject(width "bit [3:0] x" "x" "RAND_CAPTURE_WIDTH")
reject(select "int x" "x[2]" "VFE_UNSUPPORTED_INLINE_CONSTRAINT")
