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

# QUAL-150. Repeated calls share spelling but use distinct input
# declarations. Verify capture, freeze, empty intersection and siblings.
file(WRITE "${root}/paths.sv" [=[
class Leaf;
  rand int x;
  int wanted;
  constraint bounds { x inside {[0:40]}; }
endclass
class Owner;
  Leaf child;
  function new(); child=new; endfunction
endclass
module t;
  Owner a,b;
  int wanted, n, ok, checked;
  initial begin
    a=new; b=new;
    b.child.x=333;
    checked=0;
    for (n=0;n<=44;n++) begin
      wanted=n;
      a.child.wanted=44-n;
      a.child.x=71;
      ok=a.child.randomize() with { x==local::wanted; };
      if ((ok!=0)!=(n<=40)) $stop;
      if (ok!=0 && a.child.x!=n) $stop;
      if (ok==0 && a.child.x!=71) $stop;
      a.child.x=72;
      ok=a.child.randomize() with { x==wanted; };
      if ((ok!=0)!=(44-n<=40)) $stop;
      if (ok!=0 && a.child.x!=44-n) $stop;
      if (ok==0 && a.child.x!=72) $stop;
      if (a.child.randomize() with { a.child.x<4; } == 0) $stop;
      if (a.child.x<0 || a.child.x>=4) $stop;
      if (b.child.x!=333 || wanted!=n || a.child.wanted!=44-n) $stop;
      checked++;
    end
    if (checked!=45) $stop;
    a.child.x=9;
    a.child.x.rand_mode(0);
    wanted=8;
    if (a.child.randomize() with { x==local::wanted; } != 0) $stop;
    if (a.child.x!=9) $stop;
    wanted=9;
    if (a.child.randomize() with { x==local::wanted; } == 0) $stop;
    if (a.child.x!=9) $stop;
    $display("receiver paths checked");
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --Mdir "${root}/paths"
  "${root}/paths.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "paths build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/paths/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 120)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "receiver paths checked\n")
  message(FATAL_ERROR "paths trace ${rc} [${out}]")
endif()

function(reject_path name extra term pattern)
  file(WRITE "${root}/${name}.sv" "class C; rand int x; ${extra} endclass
module t; int wanted; C a,b;
initial if (a.randomize() with { ${term}; }) $stop;
endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --cc --verilator-compat --top t --Mdir "${root}/${name}"
    "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "${pattern}" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missing relation rejection ${name} [${rc}] ${err}")
  endif()
endfunction()
reject_path(foreign "" "b.x<3" "VFE_UNSUPPORTED_INLINE_CONSTRAINT")
reject_path(shadow "int a;" "a.x<3" "VSIM_UNSUPPORTED")
reject_path(random_input "rand int wanted;" "x==wanted" "VSIM_UNSUPPORTED")
reject_path(unknown_input "" "x==missing" "VSIM_UNSUPPORTED")
reject_path(callback "function void pre_randomize(); endfunction" "x==local::wanted" "VSIM_UNSUPPORTED")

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

# QUAL-151. The child's identity and frozen state must survive failed
# draws. Check results and both objects after every call, including inline.
file(WRITE "${root}/leaf.sv" [=[
class Leaf;
  rand int x;
  int kept=47;
  constraint leaf_c { x==17; }
endclass
class Parent;
  rand int y;
  rand Leaf child;
  constraint parent_c { y==23; }
endclass
module t;
  Parent p;
  Leaf l;
  int i;
  initial begin
    p=new;
    l=new;
    p.child=l;
    repeat(16) begin
      l.x=55;
      p.y=99;
      if (p.randomize()==0) $stop;
      if (l.x!=17 || p.y!=23 || l.kept!=47 || p.child!=l) $stop;
      l.x=55;
      p.y=99;
      l.x.rand_mode(0);
      if (p.randomize()!=0) $stop;
      if (p.y!=99 || l.x!=55) $stop;
      l.x.rand_mode(1);
      if (p.randomize() with {y==11;} != 0) $stop;
      if (p.y!=99 || l.x!=55) $stop;
      if (p.randomize() with {y==23;} == 0) $stop;
      if (p.y!=23 || l.x!=17) $stop;
    end
    $display("child checked");
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --Mdir "${root}/leaf"
  "${root}/leaf.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "leaf build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/leaf/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 120)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "child checked\n")
  message(FATAL_ERROR "leaf trace ${rc} [${out}]")
endif()

# Exclude graphs for which independent leaf commits could expose partial writes.
function(reject_graph name child parent pattern)
  file(WRITE "${root}/${name}.sv" "class Leaf; rand int x; ${child} endclass
class Parent; rand Leaf child; ${parent} endclass
module t; Parent p; initial begin p=new; if (p.randomize()) $stop; end endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --cc --verilator-compat --top t --Mdir "${root}/${name}"
    "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "${pattern}" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missing graph rejection ${name} [${rc}] ${err}")
  endif()
endfunction()
reject_graph(siblings "" "rand Leaf second;" "RAND_CHILD_GRAPH")
reject_graph(recursive "rand Leaf next_child;" "" "RAND_CHILD_GRAPH")
reject_graph(hook "function void post_randomize(); endfunction" "" "RAND_CHILD_GRAPH")
reject_graph(handle_scalar "" "constraint bad { child==1; }" "VSIM_UNSUPPORTED")

# QUAL-152. Independently enumerate feasibility, then challenge both arms.
file(WRITE "${root}/guarded.sv" [=[
class Pair;
  rand logic [31:0] value;
  rand int sel;
  int want=3;
  constraint bounds { sel inside {[0:2]}; value inside {[0:4]}; }
endclass
module t;
  Pair p;
  int want, s, v, mode, ok, feasible, checked, hit, miss, other;
  initial begin
    p=new;
    checked=0;
    // Exhaust all legal old states, both rand_mode flags, and one
    // impossible pin. A movable selector can always disable the pin.
    for (s=0;s<3;s++)
      for (v=0;v<5;v++)
        for (want=0;want<6;want++)
          for (mode=0;mode<4;mode++) begin
            p.sel=s;
            p.value=v;
            p.sel.rand_mode(mode[0]);
            p.value.rand_mode(mode[1]);
            feasible=((mode & 1)!=0 || s!=1 || ((mode & 2)!=0 ? want<5 : v==want)) ? 1 : 0;
            ok=p.randomize() with { if (p.sel==1) p.value==local::want; };
            if (ok!=feasible) $stop;
            if (ok==0 && (p.sel!=s || p.value!=v)) $stop;
            if ((mode & 1)==0 && p.sel!=s) $stop;
            if ((mode & 2)==0 && p.value!=v) $stop;
            if (p.sel<0 || p.sel>2 || p.value>4) $stop;
            if (ok!=0 && p.sel==1 && p.value!=want) $stop;
            checked++;
          end
    if (checked!=360) $stop;
    p.sel.rand_mode(1);
    p.value.rand_mode(1);
    want=2;
    hit=0;
    miss=0;
    other=0;
    repeat (128) begin
      p.sel=0;
      if (p.randomize() with { if (p.sel==1) p.value==want; } == 0) $stop;
      if (p.sel==1) begin
        if (p.value!=3) $stop;
        hit++;
      end else begin
        if (p.value!=3) other++;
        miss++;
      end
    end
    if (hit==0 || miss==0 || other==0) $stop;
    p.value=4;
    p.value.rand_mode(0);
    if (p.randomize() with { if (want==3) value==2; } != 0) $stop;
    if (p.value!=4) $stop;
    p.want=1;
    if (p.randomize() with { if (want==3) value==2; } == 0) $stop;
    if (p.value!=4 || want!=2 || p.want!=1) $stop;
    $display("guard cases checked");
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --Mdir "${root}/guarded"
  "${root}/guarded.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "guarded build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/guarded/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 120)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "guard cases checked\n")
  message(FATAL_ERROR "guarded trace ${rc} [${out}]")
endif()
reject_path(guard_foreign "int sel;" "if (b.sel==1) x==3" "VFE_UNSUPPORTED_INLINE_CONSTRAINT")
reject_path(guard_self "" "if (x==1) x==3" "RAND_GUARD_DOMAIN")
reject_path(guard_unknown "" "if (missing==1) x==3" "RAND_GUARD_DOMAIN")
reject_path(guard_else "int sel;" "if (sel==1) x==3; else x==4" "VFE_UNSUPPORTED_INLINE_CONSTRAINT")
reject_path(guard_width "rand bit [2:0] sel;" "if (sel==1) x==3" "RAND_GUARD_DOMAIN")
