# VSIM-M10-QUAL-141. Check state directly as well as both return values.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/scope.sv" [=[
module t;
  int x, seen, i, good, bad;
  int choices[$];
  bit [7:0] q[$];
  bit [7:0] dyn[];
  initial begin
    x=73;
    assert(std::randomize(x) with { x>99; x inside {1,2}; })
      $stop;
    else bad++;
    if(x!=73 || bad!=1) $stop;
    assert(std::randomize(x) with { x inside {1,2}; x>1; })
      good++;
    else $stop;
    if(x!=2 || good!=1) $stop;
    if(std::randomize(x) with { x inside {choices}; }) $stop;
    if(x!=2 || (x inside {choices})) $stop;
    choices='{-7, 13, -7, 99};
    seen=0;
    repeat(128) begin
      if(!std::randomize(x) with { x inside {choices}; x<20; }) $stop;
      if(x==-7) seen |= 1;
      else if(x==13) seen |= 2;
      else $stop;
      if(!(x inside {choices})) $stop;
    end
    if(seen!=3 || choices.size()!=4 || choices[0]!=-7 ||
       choices[1]!=13 || choices[2]!=-7 || choices[3]!=99) $stop;
    choices='{42};
    if(std::randomize(x) with { x inside {choices}; x<10; }) $stop;
    if(x inside {choices}) $stop;
    std::randomize(x) with { x inside {choices}; };
    if(x!=42) $stop;
    if(!std::randomize(q) with {foreach(q[j]) q[j]>9 && q[j]<2;}) $stop;
    if(q.size()!=0) $stop;
    q='{8'd3,8'd5,8'd7};
    if(std::randomize(q) with {foreach(q[j]) q[j]>9 && q[j]<2;}) $stop;
    if(q.size()!=3 || q[0]!=3 || q[1]!=5 || q[2]!=7) $stop;
    dyn=new[4];
    repeat(32) begin
      if(!std::randomize(q) with {foreach(q[j]) q[j]>8'd10 && q[j]<8'd30;}) $stop;
      if(!std::randomize(dyn) with {foreach(dyn[k]) dyn[k] inside {[1:4],9};}) $stop;
      if(q.size()!=3 || dyn.size()!=4) $stop;
      for(i=0;i<3;i++) if(q[i]<11 || q[i]>29) $stop;
      for(i=0;i<4;i++) if(dyn[i]!=9 && (dyn[i]<1 || dyn[i]>4)) $stop;
    end
    $display("scope draws ok");
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --Mdir "${root}/model"
  "${root}/scope.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "scope build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 120)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "scope draws ok\n")
  message(FATAL_ERROR "scope trace ${rc} [${out}]")
endif()

# VSIM-M10-QUAL-143. Adjacent sentinels expose a wrong base, index or write width.
file(WRITE "${root}/selection.sv" [=[
class Inner;
  bit [3:0] cells[3:1];
  int dyn[];
  int items[$];
  int n;
endclass
class Outer;
  Inner child;
endclass
module t;
  Outer top;
  int k, a[4:2], x;
  initial begin
    top=new;
    top.child=new;
    top.child.dyn=new[3];
    top.child.dyn='{12,13,14};
    top.child.cells='{4'd1,4'd2,4'd3};
    a='{22,23,24};
    k=3;
    repeat(32) begin
      if (!std::randomize(a[k]) with {a[k] inside {[7:10]};}) $stop;
      if (a[4]!=22 || a[2]!=24 || a[3]<7 || a[3]>10) $stop;
      if (!std::randomize(top.child.cells[1]) with {top.child.cells[1] inside {[11:15]};}) $stop;
      if (top.child.cells[1]<11 || top.child.cells[2]!=2 || top.child.cells[3]!=1) $stop;
      if (!std::randomize(top.child.n) with {top.child.n inside {[19:19]};}) $stop;
      if (top.child.n!=19) $stop;
    end
    k=1;
    if (!std::randomize(top.child.dyn[k]) with {top.child.dyn[k] inside {[42:42]};}) $stop;
    if (top.child.dyn[0]!=12 || top.child.dyn[1]!=42 || top.child.dyn[2]!=14) $stop;
    k=-1;
    if (std::randomize(top.child.dyn[k]) with {top.child.dyn[k] inside {[8:9]};}) $stop;
    if (top.child.dyn.size()!=3 || top.child.dyn[0]!=12 || top.child.dyn[1]!=42 || top.child.dyn[2]!=14) $stop;
    x=71;
    if (std::randomize(x) with {x inside {top.child.items};}) $stop;
    if(x!=71) $stop;
    top.child.items='{8,8,5};
    repeat (32) begin
      if(!std::randomize(x) with {x inside {top.child.items};}) $stop;
      if(x!=5 && x!=8) $stop;
    end
    if(top.child.items.size()!=3 || top.child.items[2]!=5) $stop;
    $display("checked selections");
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --Mdir "${root}/selections"
  "${root}/selection.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "selection build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/selections/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 120)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "checked selections\n")
  message(FATAL_ERROR "selection trace ${rc} [${out}]")
endif()

# VSIM-M10-QUAL-144. A valid column in the next row must not alias
# an invalid index. The last two calls observe a non-rand member.
file(WRITE "${root}/grid.sv" [=[
class Grid;
  int a[4:3][1:3];
endclass
class OuterGrid;
  Grid child;
endclass
module t;
  OuterGrid holder;
  Grid g;
  int i,j;
  initial begin
    g=new;
    holder=new;
    holder.child=g;
    for(i=3;i<=4;i++) for(j=1;j<=3;j++) g.a[i][j]=100*i+j;
    for(i=3;i<=4;i++) for(j=1;j<=3;j++) begin
      if (g.a[i][j]!=100*i+j) $stop;
      if (!std::randomize(g.a[i][j]) with {g.a[i][j] inside {[42:42]};}) $stop;
      if (g.a[i][j]!=42) $stop;
      g.a[i][j]=100*i+j;
    end
    i=3; j=4;
    if(std::randomize(g.a[i][j]) with {g.a[i][j] inside {[1:9]};}) $stop;
    g.a[i][j]=0;
    if (g.a[4][1]!=401 || g.a[4][3]!=403 || g.a[3][1]!=301 || g.a[3][3]!=303) $stop;
    // A state variable cannot be moved into range by object randomization.
    if(holder.randomize(child) with {child.a[4][2] inside {[1:6]};}) $stop;
    if(g.a[4][2]!=402) $stop;
    if(!holder.randomize(child) with {child.a[4][2] inside {[401:403]};}) $stop;
    if(g.a[4][2]!=402) $stop;
    $display("matrix checked");
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --Mdir "${root}/grid"
  "${root}/grid.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "matrix build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/grid/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 120)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "matrix checked\n")
  message(FATAL_ERROR "matrix trace ${rc} [${out}]")
endif()

# A read-only predicate cannot replace a class solver or its callbacks.
foreach(qualifier IN ITEMS "rand int field;" "function void pre_randomize(); endfunction" "constraint c { d[0]>0; }")
  string(MD5 id "${qualifier}")
  file(WRITE "${root}/state-${id}.sv" "class Leaf; int d[2]; ${qualifier} endclass
class Root; Leaf child; endclass module t; Root r; int ok;
initial ok=r.randomize(child) with {child.d[1] inside {[2:6]};}; endmodule")
  execute_process(COMMAND "${CC_MODEL}" --cc --verilator-compat --top t --Mdir "${root}/state-${id}"
    "${root}/state-${id}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "RAND_SCOPE: selected object" OR
     NOT err MATCHES "\\.sv:3" OR EXISTS "${root}/state-${id}/Vt.h")
    message(FATAL_ERROR "unsafe read-only predicate ${qualifier} ${rc} [${err}]")
  endif()
endforeach()

# VSIM-M10-QUAL-145. The finite oracle counts models independently
# of the generator. Distinct handles can alias one field at runtime.
file(WRITE "${root}/joint.sv" [=[
class Pair;
  int x,y;
endclass
module t;
  Pair p,q;
  int a,b,lo,hi,i,j,solutions,ok,checked;
  initial begin
    p=new;
    q=p;
    checked=0;
    // Independent finite oracle. All possible solutions are contained
    // in the enumerated domain because 0<=lo and b<=4.
    for(lo=0;lo<=5;lo++) for(hi=0;hi<=6;hi++) begin
      solutions=0;
      for(i=0;i<=4;i++) for(j=0;j<=4;j++)
        if (i>lo && i<hi && j>i && j<=4) solutions++;
      repeat(8) begin
        a=77; b=88;
        ok=std::randomize(a,b) with { a>lo; a<hi; b>a; b<=4; };
        if (ok!=(solutions!=0)) $stop;
        if (ok) begin
          if (!(a>lo && a<hi && b>a && b<=4)) $stop;
        end else if (a!=77 || b!=88) $stop;
        checked++;
      end
    end
    if (checked!=336) $stop;
    p.x=44; p.y=55;
    if(std::randomize(p.x,q.x) with { p.x<q.x; }) $stop;
    if(p.x!=44 || p.y!=55) $stop;
    if(!std::randomize(p.x,q.x) with { p.x==9; q.x==9; }) $stop;
    if(p.x!=9 || p.y!=55) $stop;
    if(std::randomize(p.x,p.y) with { p.x<p.y; p.y<=p.x; }) $stop;
    if(p.x!=9 || p.y!=55) $stop;
    repeat(32) begin
      if(!std::randomize(a,p.x,p.y) with { 1<a; a<8; p.x==a+1; p.y>p.x; p.y<a+4; }) $stop;
      if(!(1<a && a<8 && p.x==a+1 && p.y>p.x && p.y<a+4)) $stop;
    end
    if(!std::randomize(a,b) with { a<0; b==a; }) $stop;
    if (a>=0 || b!=a) $stop;
    $display("joint checked");
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --Mdir "${root}/joint"
  "${root}/joint.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "joint build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/joint/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 120)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "joint checked\n")
  message(FATAL_ERROR "joint trace ${rc} [${out}]")
endif()

# QUAL-146. Exercise both guard outcomes through a static property
# selected via a class queue, and cross-check scalar projections.
file(WRITE "${root}/guard.sv" [=[
class Size;
  static int limit;
endclass
class Pool;
  Size entries[$];
endclass
class Select;
  Pool pool;
  int index;
  int count;
  function void choose();
    foreach (pool.entries[i]) begin
      if (!std::randomize(index) with {
        if (pool.entries[i].limit > 1) {
          index inside {[0:pool.entries[i].limit-1]};
          index != 0;
        }
      }) $stop;
      if (Size::limit > 1 && (index<1 || index>=Size::limit)) $stop;
      count++;
    end
  endfunction
endclass
module t;
  Select s;
  Pool p;
  Size a,b;
  int gate,low,high,x,i,witnesses,ok,calls;
  initial begin
    s=new; p=new; a=new; b=new;
    p.entries.push_back(a); p.entries.push_back(b);
    s.pool=p;
    for (gate=0;gate<8;gate++) begin
      Size::limit=gate;
      repeat(8) s.choose();
    end
    if (s.count!=128) $stop;
    // Enumerate witnesses including duplicate holes, endpoints and
    // inverted intervals. Inactive constraints still require success.
    calls=0;
    for(gate=0;gate<2;gate++) for(low=0;low<=6;low++) for(high=0;high<=6;high++) begin
      witnesses=0;
      for(i=0;i<=6;i++) if(i>=low && i<=high && i!=1 && i!=2 && i!=5) witnesses++;
      repeat (4) begin
        x=77;
        ok=std::randomize(x) with {
          if (gate==1) { x inside {[low:high]}; x!=5; x!=2; x!=1; x!=2; }
        };
        if (!gate && !ok) $stop;
        if (gate && ok!=(witnesses!=0)) $stop;
        if (gate && ok && (x<low || x>high || x==1 || x==2 || x==5)) $stop;
        if (!ok && x!=77) $stop;
        calls++;
      end
    end
    if (calls!=392) $stop;
    low=32'h80000000;
    if(!std::randomize(x) with { if (gate>0) { x==low-1; } }) $stop;
    if(x!=32'h7fffffff) $stop;
    $display("guard checked");
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --Mdir "${root}/guard"
  "${root}/guard.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "guard build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/guard/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 120)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "guard checked\n")
  message(FATAL_ERROR "guard trace ${rc} [${out}]")
endif()

function(reject name expression pattern)
  file(WRITE "${root}/${name}.sv" "module t; int x,y; const int k=3; int q[$]; bit [7:0] d[];
initial if (${expression}) $stop; endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --cc --verilator-compat --top t --Mdir "${root}/${name}"
    "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "${pattern}" OR NOT err MATCHES "\\.sv:2" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missing rejection ${name} [${rc}] ${err}")
  endif()
endfunction()
reject(selfguard "std::randomize(x) with { if (x>1) { x!=0; } }" "RAND_GUARD")
reject(guardother "std::randomize(x) with { if (y>1) { y!=0; } }" "RAND_GUARD")
reject(guardsoft "std::randomize(x) with { if (y>1) { soft x!=0; } }" "VFE_UNSUPPORTED_SCOPE_RANDOMIZE")
reject(guardelse "std::randomize(x) with { if (y>1) { x!=0; } else { x==1; } }" "VFE_UNSUPPORTED_SCOPE_RANDOMIZE")
reject(duplicate "std::randomize(x,x) with { x>1; }" "VFE_UNSUPPORTED_SCOPE_RANDOMIZE")
reject(wrap "std::randomize(x,y) with { x==y+1; }" "RAND_JOINT: addition may overflow")
reject(product "std::randomize(x,y) with { x==y*2; }" "VFE_UNSUPPORTED_SCOPE_RANDOMIZE")
reject(mismatched_element "std::randomize(q[0]) with { q[1] inside {[1:3]}; }" "VFE_UNSUPPORTED_SCOPE_RANDOMIZE")
reject(sliced "std::randomize(d[0][1:0]) with { d[0][1:0] inside {[1:3]}; }" "VFE_UNSUPPORTED_SCOPE_RANDOMIZE")
reject(overspecified "std::randomize(d[0][1]) with { d[0][1] inside {[0:1]}; }" "RAND_SCOPE")
reject(readonly "std::randomize(k)" "VFE_UNSUPPORTED_SCOPE_RANDOMIZE")
reject(multi "std::randomize(x,y)" "VFE_UNSUPPORTED_SCOPE_RANDOMIZE")
reject(wrong "std::randomize(x) with { x>5; y==6; }" "VFE_UNSUPPORTED_SCOPE_RANDOMIZE")
reject(mismatch "std::randomize(x) with { x inside {d}; }" "RAND_SCOPE")
reject(index "std::randomize(q) with { foreach(q[j]) q[x]==42; }" "VFE_UNSUPPORTED_SCOPE_RANDOMIZE")

# A missing four-state lowering must never be presented as a semantic X.
# Before the fix !randomize evaluated to X and skipped the stop with x=0.
function(reject_four name body reason)
  file(WRITE "${root}/${name}.sv" "module t; bit [3:0] x; initial begin\n${body}\nend endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --cc --4state --top t --Mdir "${root}/${name}"
    "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED" OR NOT err MATCHES "${reason}"
      OR NOT err MATCHES "\\.sv:2" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missing four-state rejection ${name} [${rc}] ${err}")
  endif()
endfunction()
reject_four(value_four "if(!std::randomize(x) with {x==2;}) $stop;" "four-state std::randomize")
reject_four(task_four "std::randomize(x);" "four-state std::randomize")
# VpiPowerOp (**) is supported in --4state (VSIM-M10-QUAL-389); keep verifying that
# the four-state operator and system-function dispatchers reject unsupported lowerings.
reject_four(replication_four "if (({x{1'b1}}) != 1) $stop;" "four-state invalid replication")
reject_four(sysfunc_four "if ($system(\"true\") != 1) $stop;" "four-state system function")
