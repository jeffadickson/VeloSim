# Compare two independent object streams, replay, class and field modes,
# dynamic dispatch, hooks and untouched data. No completion-marker oracle.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/objects.sv" [=[
class Base;
  rand bit [4:0] a;
  int kept=71;
  int pres, posts;
  function void clear_count(); pres=0; posts=0; endfunction
  function void init(); clear_count; endfunction
  function void pre_randomize(); pres++; endfunction
  function void post_randomize(); posts++; endfunction
endclass
class Child extends Base;
  rand int b;
endclass
module t;
  Child x,y;
  Base h;
  int first, prev, changed, high;
  string saved;
  initial begin
    x=new; y=new; h=x;
    x.pres=99; x.init;
    if (x.pres != 0) $stop;
    h.srandom(8137); y.srandom(8137);
    saved=x.get_randstate();
    repeat (1024) begin
      if(h.randomize() != 1) $stop;
      if(y.randomize() != 1) $stop;
      if(x.a !== y.a || x.b !== y.b || x.kept != 71 || x.a > 31) $stop;
      if(x.b != prev) changed++;
      if(x.a >= 16) high++;
      prev=x.b;
      if(x.pres == 1) first=x.b;
    end
    if(changed < 1000 || high < 400 || high > 625 || x.posts != 1024 || x.pres != 1024) $stop;
    x.set_randstate(saved);
    if(x.randomize() != 1 || x.b !== first) $stop;
    h.rand_mode(0);
    x.b=34; x.a=11;
    if(x.randomize() != 1 || x.a!=11 || x.b!=34) $stop;
    x.b.rand_mode(1);
    if(x.b.rand_mode() != 1 || x.a.rand_mode() != 0) $stop;
    if(h.randomize() != 1 || x.a!=11 || x.b==34) $stop;
    $display("draws %0d", x.posts);
    $finish;
  end
endmodule
]=])
function(simulate name expected pattern)
  execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --Mdir "${root}/${name}"
    "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
  if(NOT rc STREQUAL "0")
    message(FATAL_ERROR "build ${name} ${rc} ${err}")
  endif()
  execute_process(COMMAND "${root}/${name}/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 120)
  # Require an exact diagnostic prefix before checking the unchanged
  # completion trace when the model deliberately exercises contradictions.
  if(ARGC GREATER 3)
    string(REPLACE "\r" "" out "${out}")
    string(REPLACE "\\" "/" out "${out}")
    string(FIND "${out}" "${ARGV3}" pos)
    if(NOT pos EQUAL 0)
      message(FATAL_ERROR "diagnostic mismatch ${name} [${out}]")
    endif()
    string(LENGTH "${ARGV3}" prefix_length)
    string(SUBSTRING "${out}" ${prefix_length} -1 out)
  endif()
  if(NOT rc STREQUAL "${expected}" OR NOT "${out}${err}" MATCHES "${pattern}")
    message(FATAL_ERROR "run ${name} ${rc} [${out}] [${err}]")
  endif()
endfunction()
simulate(objects 0 "^draws 1027\n$")
file(WRITE "${root}/invalid.sv" [=[
class C; rand byte x; endclass
module t; C c; initial begin c=new; c.set_randstate("broken"); $finish; end endmodule
]=])
simulate(invalid 1 "VSIM_INVALID_RANDOM_STATE")

function(reject name decl body pattern)
  file(WRITE "${root}/${name}.sv" "${decl}\nmodule t; C c; initial begin c=new; ${body} $finish; end endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --cc --verilator-compat --top t --Mdir "${root}/${name}"
    "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 300)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "${pattern}" OR NOT err MATCHES "${name}.sv:2" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missed ${name} ${rc} [${err}]")
  endif()
endfunction()
set(plain "class C; rand byte x; endclass")
# An inline hard conjunction constrains only the current draw. This
# exercises statement and expression calls through a base handle.
file(WRITE "${root}/inline.sv" [=[
class Base;
  rand int x;
  rand bit [3:0] y;
  int posts, pres;
  constraint floor_c {x >= 2;}
  function void pre_randomize(); pres++; endfunction
  function void post_randomize(); posts++; endfunction
endclass
class Derived extends Base;
  constraint ceiling_c {x <= 5;}
endclass
module t;
  Base p;
  Derived d;
  int i,seen;
  initial begin
    d=new; p=d; p.srandom(2238);
    for(i=0;i<256;i++) begin
      if(p.randomize() with {x>2 && x<=8; y==6;} != 1) $stop;
      if(d.x<3 || d.x>5 || d.y!=6) $stop;
      seen=seen | (1 << d.x);
    end
    if(seen!=56 || d.posts!=256) $stop;
    p.randomize() with {x==4; y==7;};
    if(d.x!=4 || d.y!=7 || d.posts!=257) $stop;
    if(p.randomize() with {x==6;} != 0) $stop;
    if(d.x!=4 || d.y!=7 || d.posts!=257) $stop;
    p.y.rand_mode(0);
    if(p.randomize() with {x==2; y==1;} != 0) $stop;
    if(d.x!=4 || d.y!=7 || d.posts!=257) $stop;
    if(p.randomize() with {x==2; y==7;} != 1) $stop;
    if(d.x!=2 || d.y!=7 || d.posts!=258) $stop;
    if(p.randomize() with {x==1; x==3;}) $stop;
    if(d.x!=2 || d.posts!=258 || d.pres!=261) $stop;
    d.y.rand_mode(1);
    repeat(64) begin
      if(p.randomize()!=1) $stop;
      if(d.x<2 || d.x>5) $stop;
      seen=seen | (1 << d.x);
    end
    if(seen!=60 || d.posts!=322 || d.pres!=325) $stop;
    $display("inline %0d %0d %0d", seen, d.posts, d.pres);
    $finish;
  end
endmodule
]=])
simulate(inline 0 "^inline 60 322 325\n$")
file(WRITE "${root}/inline_mixed.sv" "${plain}\nmodule t; C c; initial begin
  c=new; c.x=2;
  c.randomize() with {x==1; x!=2;};
  if (c.x!=1) $stop;
  if (c.randomize() with {x==1; x!=1;}) $stop;
  if (c.x!=1) $stop;
  $display(\"decimal exclusion checked\"); $finish; end endmodule\n")
simulate(inline_mixed 0 "^decimal exclusion checked\n$")
reject(inline_mixed_soft "${plain}" "c.randomize() with {x==1; soft x!=2;};" "VFE_UNSUPPORTED_INLINE_CONSTRAINT")
reject(inline_expr "${plain}" "if(c.randomize() with {soft x==1;}) $stop;" "VFE_UNSUPPORTED_INLINE_CONSTRAINT")
reject(inline_unknown "${plain}" "if(c.randomize() with {z==1;}) $stop;" "inline constraint requires visible")
# The selected call must now execute and keep its transient activation.
file(WRITE "${root}/inline_select.sv" "${plain}\nmodule t; C c; initial begin
  c=new; c.x=7; c.x.rand_mode(0);
  c.randomize(x) with {x==1;};
  if (c.x!=1 || c.x.rand_mode()!=0) $stop;
  $display(\"selected draw checked\"); $finish; end endmodule\n")
simulate(inline_select 0 "^selected draw checked\n$")
reject(inline_select_soft "${plain}" "c.randomize(x) with {soft x==1;};" "VFE_UNSUPPORTED_INLINE_CONSTRAINT")
reject(inline_method "class C; rand int x; function int randomize(); return 1; endfunction endclass" "c.randomize() with {x==1;};" "inline randomization requires a built-in object randomize call")
reject(base "class P;rand byte x;constraint bad {x==1;x!=2;} endclass class C extends P; endclass" "if(c.randomize()) $stop;" "requires constraint solving")
reject(derived "${plain} class D extends C; constraint bad {x!=2;} endclass" "if(c.randomize()) $stop;" "requires constraint solving")
file(WRITE "${root}/cyclic.sv" "class C; randc byte x; endclass
module t; C c; bit [255:0] seen; initial begin c=new;
  repeat (3) begin seen=0; repeat (256) begin if (!c.randomize()) $stop; seen[unsigned'(c.x)]=1; end if (seen!='1) $stop; end
  $display(\"cycles checked\"); $finish; end endmodule\n")
simulate(cyclic 0 "^cycles checked\n$")
# Explicit activation includes disabled fields and restores their modes.
file(WRITE "${root}/list_activation.sv" "${plain}\nmodule t; C c; int changed; initial begin
  c=new; c.x.rand_mode(0);
  repeat (32) begin
    c.x=17;
    if (!c.randomize(x) || c.x.rand_mode()!=0) $stop;
    if (c.x!=17) changed=1;
  end
  if (!changed) $stop;
  $display(\"activation checked\"); $finish; end endmodule\n")
simulate(list_activation 0 "^activation checked\n$")
reject(selection_missing "${plain}" "if(c.randomize(x,missing)) $stop;" "RAND_ARGUMENT")
reject(selection_static "class C; static int x; endclass" "if(c.randomize(x)) $stop;" "RAND_ACTIVATION")
file(WRITE "${root}/selection_constraint.sv" "class C; rand int x; constraint fixed_x {x==4;} endclass
module t; C c; initial begin
  c=new; c.x=99; c.x.rand_mode(0);
  if (!c.randomize(x) || c.x!=4 || c.x.rand_mode()!=0) $stop;
  $display(\"constrained activation checked\"); $finish; end endmodule\n")
simulate(selection_constraint 0 "^constrained activation checked\n$")
reject(selection_constraint_multi "class C; rand int x, y; constraint fixed_x {x==4;} endclass" "if(c.randomize(x,y)) $stop;" "RAND_ACTIVATION")
reject(selection_pair "class L;rand int x;endclass class C; L a,b; endclass" "if(c.randomize(a,b)) $stop;" "RAND_ACTIVATION")
file(WRITE "${root}/wide_scalar.sv" [=[
class C; rand bit [64:0] x; endclass
module t;
  C a, b;
  bit [64:0] first, seen;
  string state;
  initial begin
    a=new; b=new;
    a.srandom(9137); b.srandom(9137);
    state=a.get_randstate();
    for (int i=0; i<128; i++) begin
      if (!a.randomize() || !b.randomize()) $stop;
      if (a.x != b.x) $stop;
      if (i==0) first = a.x;
      seen |= a.x;
    end
    if (seen != {65{1'b1}}) $stop;
    a.set_randstate(state);
    if (!a.randomize() || a.x != first) $stop;
    a.x.rand_mode(0);
    a.x = 65'h10000000000000005;
    if (!a.randomize() || a.x != 65'h10000000000000005) $stop;
    $display("wide65 checked");
    $finish;
  end
endmodule
]=])
simulate(wide_scalar 0 "^wide65 checked\n$")
file(WRITE "${root}/wide_types.sv" "class C; rand bit signed [64:0] x; rand logic [64:0] y; endclass
module t; C c; bit negative, positive; logic [64:0] seen; initial begin c=new; seen=0;
  repeat (64) begin if (!c.randomize()) $stop; if (c.x<0) negative=1; else positive=1; seen|=c.y; end
  if (!negative || !positive || seen!='1) $stop;
  $display(\"wide types checked\"); $finish; end endmodule\n")
simulate(wide_types 0 "^wide types checked\n$")
reject(ordinary "class C; int x; endclass" "c.x.rand_mode(1);" "rand_mode needs a rand field")

# Direct membership checks intentionally use comparisons rather than
# reusing the compiler's inside expression implementation as the oracle.
file(WRITE "${root}/sets.sv" [=[
class Base;
  rand bit [3:0] x;
  rand int y;
  int posts;
  constraint a { x inside {12, [1:4], 3, [3:5], 12, [14:21]}; y inside {[2:9]}; }
  function void post_randomize(); posts++; endfunction
endclass
class Child extends Base;
  constraint b { x inside {2, 3, [5:13], 15}; y <= 4; }
endclass
module t;
  Base p; Child c;
  int seen,i;
  initial begin
    c=new; p=c; p.srandom(2238);
    for(i=0;i<512;i++) begin
      if(p.randomize()!=1) $stop;
      if(c.x!=2 && c.x!=3 && c.x!=5 && c.x!=12 && c.x!=15) $stop;
      if(c.y<2 || c.y>4) $stop;
      seen=seen | (1 << c.x);
    end
    if(seen!=36908) $stop;
    if(p.randomize() with {x inside {0,[11:13]}; y inside {1,4,7};} != 1) $stop;
    if(c.x!=12 || c.y!=4 || c.posts!=513) $stop;
    if(p.randomize() with {x inside {0,1,8,14};}) $stop;
    if(c.x!=12 || c.y!=4 || c.posts!=513) $stop;
    c.x.rand_mode(0); c.x=4;
    if(p.randomize()) $stop;
    if(c.x!=4 || c.y!=4 || c.posts!=513) $stop;
    c.x=5;
    if(p.randomize()!=1 || c.x!=5 || c.posts!=514) $stop;
    $display("sets %0d %0d",seen,c.posts);
    $finish;
  end
endmodule
]=])
simulate(sets 0 "^sets 36908 514\n$")
reject(dangling_set "${plain}" "if(c.randomize() with {x inside {1,};}) $stop;" "expected expression")
reject(dynamic_set "${plain}" "if(c.randomize() with {x inside {1,[2:x]};}) $stop;" "VFE_UNSUPPORTED_INLINE_CONSTRAINT")
reject(reversed_set "${plain}" "c.randomize() with {x inside {[7:3]};};" "VFE_UNSUPPORTED_INLINE_CONSTRAINT")
reject(opaque_set "class C; rand int x; constraint k {x inside {1,2}; x!=1;} endclass" "if(c.randomize()) $stop;" "requires constraint solving")

# Original compiler boundary case, now verified by executing 128 draws.
file(WRITE "${root}/one.sv" [=[
class C; rand bit x; endclass
module t;
 C c; int r,ones;
 initial begin
   c=new; c.srandom(71);
   repeat(128) begin
     r=c.randomize();
     if(r!=1) $stop;
     if(c.x) ones++;
   end
   if(ones<32 || ones>96) $stop;
   $display("both values");
   $finish;
 end
endmodule
]=])
simulate(one 0 "^both values\n$")
reject(prototype "class C; rand int x; extern constraint k; endclass constraint C::k {x==3;}" "if(c.randomize()) $stop;" "requires constraint solving")

# Solve hard intervals atomically across a dynamic family. Disabled
# fields constrain feasibility. A failed draw cannot call post_randomize.
file(WRITE "${root}/interval.sv" [=[
class Parent;
  rand int x;
  rand bit [3:0] y;
  rand byte z;
  int posts;
  constraint lower { x > 0 && x <= 9; y >= 4; z < 0; }
  function void post_randomize(); posts++; endfunction
endclass
class Child extends Parent;
  constraint upper { x < 5; y == 7; }
endclass
class Impossible extends Parent;
  constraint conflict { x >= 10; }
endclass
class Overflow;
  rand bit [2:0] x;
  constraint outside_width { x == 8; }
endclass
module t;
  Parent h; Child c; Impossible bad; Overflow narrow;
  int i,seen;
  initial begin
    c=new; h=c; h.srandom(861);
    for(i=0;i<512;i++) begin
      if(h.randomize()!=1) $stop;
      if(c.x<1 || c.x>4 || c.y!=7 || c.z>=0) $stop;
      seen=seen | (1 << c.x);
    end
    if(seen!=30 || c.posts!=512) $stop;
    c.y.rand_mode(0); c.y=6; c.x=999;
    if(h.randomize()!=0 || c.x!=999 || c.y!=6 || c.posts!=512) $stop;
    c.y=7;
    if(h.randomize()!=1 || c.posts!=513 || c.y!=7) $stop;
    bad=new; h=bad; bad.x=45; bad.y=3;
    if(h.randomize()!=0 || bad.x!=45 || bad.y!=3 || bad.posts!=0) $stop;
    narrow=new; narrow.x=5;
    if(narrow.randomize()!=0 || narrow.x!=5) $stop;
    $display("intervals checked");
    $finish;
  end
endmodule
]=])
set(warning "%Warning-UNSATCONSTR: ${root}/interval.sv")
string(CONCAT conflicts
  "${warning}:13: Unsatisfied constraint: 'constraint conflict { x >= 10; }'\n"
  "${warning}:6: Unsatisfied constraint: 'constraint lower { x > 0 && x <= 9; y >= 4; z < 0; }'\n"
  "${warning}:17: Unsatisfied constraint: 'constraint outside_width { x == 8; }'\n")
simulate(interval 0 "^intervals checked\n$" "${conflicts}")
reject(mixed "class C; rand int x;constraint k { x==1; x!=1; } endclass" "if(c.randomize()) $stop;" "requires constraint solving")
reject(soft_block "class C; rand int x;constraint k { soft x==1; } endclass" "if(c.randomize()) $stop;" "requires constraint solving: RAND_OPAQUE 'k' at .*soft_block.sv:1:")
reject(shadow "class P;rand int x;constraint k {x==1;} endclass class C extends P;rand int x;endclass" "if(c.randomize()) $stop;" "requires constraint solving: RAND_DOMAIN 'k' at .*shadow.sv:1:")
reject(override_block "class P;rand int x;constraint k {x==1;} endclass class C extends P;constraint k {x==2;} endclass" "if(c.randomize()) $stop;" "requires constraint solving: RAND_OVERRIDE 'k' at .*override_block.sv:1:")
reject(oversize "class C;rand int x;constraint k {x==2147483648;} endclass" "if(c.randomize()) $stop;" "requires constraint solving")

# A constant interpreter must not turn a function containing a
# weighted choice into its zero-initialized local result.
file(WRITE "${root}/weighted.sv" [=[
module t;
  int calls, light, heavy, zero, i;
  function automatic int weight(input int w);
    calls++;
    return w;
  endfunction
  function automatic int chosen();
    int x;
    randcase 0: x=1; 1: x=42; endcase
    return x;
  endfunction
  initial begin
    if(chosen()!=42) $stop;
    randcase 0: zero++; 0: zero++; endcase
    for(i=0;i<4096;i++) begin
      randcase
        weight(0): zero++;
        weight(1): light++;
        weight(3): heavy++;
      endcase
    end
    if(zero!=0 || calls!=12288 || light+heavy!=4096 || light<800 || light>1250) $stop;
    $display("weighted checks");
    $finish;
  end
endmodule
]=])
simulate(weighted 0 "^weighted checks\n$")
# A finite production is executable. The exact old rejection case must
# now stop the model before the following finish. Recursion remains invalid.
file(WRITE "${root}/sequence_stmt.sv" "${plain}\nmodule t; C c; initial begin c=new; randsequence (a) a : { $stop; }; endsequence $finish; end endmodule\n")
simulate(sequence_stmt 1 "Verilog [$]stop")
reject(sequence_cycle "${plain}" "randsequence (a) a : a; endsequence" "VFE_UNSUPPORTED_RANDSEQUENCE")
reject(real_weight "${plain}" "randcase 1.5: ; endcase" "integral weight")
execute_process(COMMAND "${CC_MODEL}" --cc --4state --verilator-compat --top t --Mdir "${root}/weighted_four"
  "${root}/weighted.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 300)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "four-state randcase weights" OR EXISTS "${root}/weighted_four/Vt.h")
  message(FATAL_ERROR "four-state choice silently accepted ${rc} [${err}]")
endif()

# VSIM-M10-QUAL-098. Shared length aliases, signed byte patterns, loop
# constraints, frozen arrays and unsuccessful draws with no publication.
file(WRITE "${root}/arrays.sv" [=[
class Packet;
  rand int n;
  rand byte data[];
  rand int q[$];
  int posts;
  constraint lengths { n inside {[2:6]}; data.size == n; q.size() == n; }
  constraint ranges {
    foreach (q[i]) q[i] inside {[10:20]};
    q[0] != q[q.size()-1];
    foreach (data[j]) data[j] inside {8'h00,8'hff};
  }
  function void post_randomize(); posts++; endfunction
endclass
module t;
  Packet p;
  int i,j,seen;
  initial begin
    p=new; p.srandom(2238);
    repeat (128) begin
      if (!p.randomize()) $stop;
      if (p.n<2 || p.n>6 || p.q.size()!=p.n || p.data.size()!=p.n) $stop;
      if (p.q[0]==p.q[p.n-1]) $stop;
      for (j=0;j<p.n;j++) begin
        if (p.q[j]<10 || p.q[j]>20) $stop;
        if (p.data[j]!==8'h00 && p.data[j]!==8'hff) $stop;
      end
      seen |= 1 << p.n;
    end
    if (!p.randomize() with {q.size()==3; q[0]==11;}) $stop;
    if (p.n!=3 || p.q[0]!=11 || p.data.size()!=3) $stop;
    i=p.q[1];
    if (p.randomize() with {q.size()==8;}) $stop;
    if (p.n!=3 || p.q.size()!=3 || p.q[1]!=i || p.posts!=129) $stop;
    $display("arrays %0d %0d",seen,p.posts);
    $finish;
  end
endmodule
]=])
simulate(arrays 0 "^arrays 124 129\n$")
file(WRITE "${root}/pairs.sv" [=[
class Pair;
  rand int q[$];
  rand int a[];
  int post;
  constraint c {
    q.size()>1; q.size()<6;
    q[0]>100; q[1]==q[0]+1;
    a.size() inside {[3:5]};
    foreach(a[i]) { a[i] inside {[1:100]}; }
    a[0]<50; a[a.size()-1]>50;
  }
  function void post_randomize(); post++; endfunction
endclass
module t;
  Pair p;
  int i, j, mask, old;
  initial begin
    p=new; p.srandom(2238);
    for(i=0;i<128;i++) begin
      if(!p.randomize()) $stop;
      if(p.q.size()<2 || p.q.size()>5 || p.q[0]<=100 || p.q[1]!=p.q[0]+1) $stop;
      if(p.a.size()<3 || p.a.size()>5 || p.a[0]>=50 || p.a[p.a.size()-1]<=50) $stop;
      for(j=0;j<p.a.size();j++) if(p.a[j]<1 || p.a[j]>100) $stop;
      mask |= 1 << p.q.size();
    end
    p.a.rand_mode(0);
    old=p.a[0];
    if(!p.randomize() || p.a[0]!=old || p.a.rand_mode()) $stop;
    p.a[0]=99;
    old=p.q[0];
    if(p.randomize() || p.a[0]!=99 || p.q[0]!=old || p.post!=129) $stop;
    p.a.rand_mode(1);
    if(!p.randomize()) $stop;
    $display("pairs %0d %0d",mask,p.post);
    $finish;
  end
endmodule
]=])
simulate(pairs 0 "^pairs 60 130\n$")
reject(bounded "class C; rand int a[$:3]; endclass" "if(c.randomize()) $stop;" "requires constraint solving: RAND_ARRAY_SHAPE 'a' at .*bounded.sv:1:")
reject(binder "class C; rand int a[]; constraint k {a.size()==4; foreach(a[i]) a[j]<5;} endclass" "if(c.randomize()) $stop;" "requires constraint solving")
reject(open_length "class C; rand int a[]; constraint k {a.size()>2;} endclass" "if(c.randomize()) $stop;" "unsupported dependent or unbounded")
reject(dependent "class C; rand int a[]; constraint k {a.size()==4; a[0]==a[1]+1; a[0]>3;} endclass" "if(c.randomize()) $stop;" "unsupported dependent or unbounded")

file(WRITE "${root}/frozen.sv" [=[
class Frame;
  rand int count;
  rand int a[];
  rand int b[$];
  int calls;
  constraint shape { count inside {0,2,4}; b.size()==count; a.size()==count; }
  constraint elems { foreach(a[i]) a[i] inside {1,7,11}; }
  function void post_randomize(); calls++; endfunction
endclass
module t;
  Frame f;
  int i,old;
  initial begin
    f=new;
    if(!f.randomize() with {count==0;}) $stop;
    if(f.a.size()!=0 || f.b.size()!=0) $stop;
    if(!f.randomize() with {b.size()==2;}) $stop;
    old=f.a[0];
    f.a.rand_mode(0);
    repeat(20) begin
      if(!f.randomize() || f.count!=2 || f.b.size()!=2 || f.a[0]!=old) $stop;
    end
    if(f.randomize() with {b.size()==4;}) $stop;
    f.a.rand_mode(1);
    f.count.rand_mode(0);
    if(f.randomize() with {a.size()==4;}) $stop;
    f.count.rand_mode(1);
    if(!f.randomize() with {a.size()==4;}) $stop;
    f.rand_mode(0);
    if(!f.randomize()) $stop;
    if(f.count!=4 || f.a.size()!=4 || f.b.size()!=4 || f.calls!=24) $stop;
    $display("frozen %0d",f.calls);
    $finish;
  end
endmodule
]=])
simulate(frozen 0 "^frozen 24\n$")

# VSIM-M10-QUAL-099. Exercise inherited fixed and dynamic reductions,
# the full 8-bit product target domain and frozen contradictory operands.
file(WRITE "${root}/reduce.sv" [=[
class Base;
  rand int payload[];
  constraint shape { payload.size()==5; payload.sum()==200; }
endclass
class Frame extends Base;
  rand bit [7:0] flags[3];
  rand bit [7:0] data[];
  rand bit [7:0] product;
  constraint bits { flags.or()!=0; data.size()==4; product==data.product(); }
  int calls;
  function void post_randomize(); calls++; endfunction
endclass
module t;
  Frame f;
  int i,j,acc;
  bit [7:0] prod;
  initial begin
    f=new; f.srandom(2238);
    for(i=0;i<64;i++) begin
      if(!f.randomize()) $stop;
      if(f.payload.size()!=5 || f.data.size()!=4) $stop;
      acc=0;
      for(j=0;j<5;j++) acc+=f.payload[j];
      if(acc!=200 || (f.flags[0]|f.flags[1]|f.flags[2])==0) $stop;
      prod=1;
      for(j=0;j<4;j++) prod*=f.data[j];
      if(f.product!=prod) $stop;
    end
    f.product.rand_mode(0);
    for(i=0;i<256;i++) begin
      f.product=i;
      if(!f.randomize()) $stop;
      prod=1;
      for(j=0;j<4;j++) prod*=f.data[j];
      if(prod!=i || f.product!=i) $stop;
    end
    f.data.rand_mode(0);
    f.product=0;
    if(f.randomize() || f.calls!=320) $stop;
    $display("reductions %0d",f.calls);
    $finish;
  end
endmodule
]=])
simulate(reduce 0 "^reductions 320\n$")
reject(coupled "class C; rand int a[]; rand int r; constraint c {a.size()==3; r==a.sum(); r<4;} endclass" "if(c.randomize()) $stop;" "unsupported dependent or unbounded")
reject(filtered "class C; rand int a[]; constraint c {a.size()==3; a.sum() with (item*2)==6;} endclass" "if(c.randomize()) $stop;" "requires constraint solving")
reject(two_folds "class C; rand int a[]; constraint c {a.size()==3; a.sum()==6; a.product()==6;} endclass" "if(c.randomize()) $stop;" "requires constraint solving")

file(WRITE "${root}/targets.sv" [=[
// Check the complete set of fixed 8-bit targets against procedural folds.
class C;
  rand bit [7:0] a0[3];
  rand bit [7:0] r0;
  constraint c0 { a0.sum()==r0; }
  rand bit [7:0] a1[3];
  rand bit [7:0] r1;
  constraint c1 { a1.xor()==r1; }
  rand bit [7:0] a2[3];
  rand bit [7:0] r2;
  constraint c2 { a2.and()==r2; }
  rand bit [7:0] a3[3];
  rand bit [7:0] r3;
  constraint c3 { a3.or()==r3; }
  rand bit [7:0] a4[3];
  rand bit [7:0] r4;
  constraint c4 { a4.product()==r4; }
endclass
module t;
  C c;
  int i;
  bit [7:0] v;
  initial begin
    c=new; c.srandom(2238);
    c.r0.rand_mode(0);
    c.r1.rand_mode(0);
    c.r2.rand_mode(0);
    c.r3.rand_mode(0);
    c.r4.rand_mode(0);
    for(i=0;i<256;i++) begin
      c.r0=i;
      c.r1=i;
      c.r2=i;
      c.r3=i;
      c.r4=i;
      if(!c.randomize()) $stop;
      v=c.a0[0] + c.a0[1] + c.a0[2];
      if(v!=i || c.r0!=i) $stop;
      v=c.a1[0] ^ c.a1[1] ^ c.a1[2];
      if(v!=i || c.r1!=i) $stop;
      v=c.a2[0] & c.a2[1] & c.a2[2];
      if(v!=i || c.r2!=i) $stop;
      v=c.a3[0] | c.a3[1] | c.a3[2];
      if(v!=i || c.r3!=i) $stop;
      v=c.a4[0] * c.a4[1] * c.a4[2];
      if(v!=i || c.r4!=i) $stop;
    end
    $display("targets %0d",i);
    $finish;
  end
endmodule
]=])
simulate(targets 0 "^targets 256\n$")

# A positive fixed extent cannot satisfy an empty element domain.
# Reject before checking any uninitialized candidate elements.
file(WRITE "${root}/empty_fixed.sv" [=[
class C;
  rand bit [2:0] a[3];
  constraint k { foreach(a[i]) a[i] > 7; }
endclass
module t;
  C c;
  initial begin
    c=new;
    if(c.randomize()) $stop;
    $display("empty rejected");
    $finish;
  end
endmodule
]=])
simulate(empty_fixed 0 "^empty rejected\n$")

# A shared map count fixes queue length. Never invent keys to satisfy a
# cardinality or mutate storage on an inconsistent or disabled draw.
file(WRITE "${root}/maps.sv" [=[
class C;
  rand bit [7:0] m[string];
  rand int n[int];
  rand int count;
  rand bit [3:0] q[$];
  constraint keys {
    m.size() == count;
    n.size() == count;
    q.size() == count;
    foreach (m[i]) m[i] inside {11, 29, 47};
    foreach (n[j]) n[j] == 42;
  }
endclass
module t;
  C c;
  int seen, prior;
  initial begin
    c=new;
    c.srandom(2238);
    c.m["x"]=0; c.m["y"]=0; c.n[7]=0;
    if(c.randomize()) $stop;
    if(c.m["x"]!=0 || c.n[7]!=0 || c.q.size()!=0) $stop;
    c.n[-3]=0;
    repeat(128) begin
      if(!c.randomize()) $stop;
      if(c.count!=2 || c.q.size()!=2 || c.m.size()!=2 || c.n.size()!=2) $stop;
      if(!(c.m["x"] inside {11,29,47}) || !(c.m["y"] inside {11,29,47})) $stop;
      if(c.n[-3]!=42 || c.n[7]!=42) $stop;
      if(c.m["x"]!=prior) seen++;
      prior=c.m["x"];
    end
    if(seen<2) $stop;
    c.m.rand_mode(0);
    c.m["x"]=9;
    if(c.randomize()) $stop;
    if(c.m["x"]!=9 || c.m.size()!=2) $stop;
    $display("maps 128");
    $finish;
  end
endmodule
]=])
simulate(maps 0 "^maps 128\n$")
reject(map_index "class C; rand int a[int]; constraint k {a[1] == 4;} endclass"
  "if(c.randomize()) $stop;" "VSIM_UNSUPPORTED")
reject(map_reduce "class C; rand int a[string]; constraint k {a.sum() == 4;} endclass"
  "if(c.randomize()) $stop;" "VSIM_UNSUPPORTED")

# A loop over a sparse signed domain must follow existing keys, including
# when continue takes the increment path or the map is empty on entry.
file(WRITE "${root}/signed_keys.sv" [=[
module t;
  bit [7:0] m[int];
  int visits;
  initial begin
    foreach(m[i]) $stop;
    m[-3]=4; m[18]=5;
    foreach(m[i]) begin
      visits++;
      if(visits==1) begin
        if(i!=-3 || m[i]!=4) $stop;
        continue;
      end
      if(i!=18 || m[i]!=5) $stop;
    end
    if(visits!=2) $stop;
    $display("keys 2");
    $finish;
  end
endmodule
]=])
simulate(signed_keys 0 "^keys 2\n$")

# Check actual emitted values independently of the randomize return code.
# Exhaustion is a diagnostic and cannot be treated as proven infeasibility.
file(WRITE "${root}/indexed.sv" [=[
class C;
  rand int data[5];
  rand bit [2:0] bits[4];
  rand int dyn[];
  rand int mask[4];
  constraint c {
    foreach(data[i]) data[i] inside {[1:10]};
    data.sum() with ((item.index % 2 == 0) ? item : item * 2) <= 30;
    bits.product() with (int'(item) + item.index + 1) <= 1000;
    dyn.size()==5;
    dyn.sum() with (item.index * 2) == 20;
    mask.and() with (item | item.index) != 0;
  }
endclass
class Impossible;
  rand int a[3];
  constraint c { a.sum() with (item.index) == 4; }
endclass
module t;
  C c;
  Impossible nope;
  int i, total, prod, word, prior, varied;
  initial begin
    nope=new; nope.a[1]=31;
    if(nope.randomize() || nope.a[1]!=31) $stop;
    c=new; c.srandom(2238);
    repeat(128) begin
      if(!c.randomize() || c.dyn.size()!=5) $stop;
      total=0; prod=1; word=-1;
      for(i=0;i<5;i++) begin
        if(c.data[i]<1 || c.data[i]>10) $stop;
        total+=c.data[i];
        if(i%2) total+=c.data[i];
        if(i<4) prod*=c.bits[i]+i+1;
        if(i<4) word=word & (c.mask[i] | i);
      end
      if(total>30 || prod>1000 || word==0) $stop;
      if(prior!=total) varied++;
      prior=total;
    end
    if(varied<2) $stop;
    c.data.rand_mode(0);
    c.data[0]=100;
    if(c.randomize() || c.data[0]!=100) $stop;
    $display("indexed 128");
    $finish;
  end
endmodule
]=])
simulate(indexed 0 "^indexed 128\n$")
file(WRITE "${root}/signed_iterator.sv" [=[
class C;
  rand byte a[2];
  constraint check_signed { a.sum() with (int'(item)+item.index) == 0; }
endclass
module t;
  C c;
  initial begin
    c=new; c.a[0]=-1; c.a[1]=0; c.a.rand_mode(0);
    if(!c.randomize()) $stop;
    $display("signed cast");
    $finish;
  end
endmodule
]=])
simulate(signed_iterator 0 "^signed cast\n$")
file(WRITE "${root}/limited_search.sv" [=[
class C;
  rand int a[3];
  constraint impossible { foreach(a[i]) a[i] inside {[1:2]}; a.sum() with (item + item.index) == 100; }
endclass
module t;
  C c;
  initial begin
    c=new;
    if(c.randomize()) $stop;
    $finish;
  end
endmodule
]=])
simulate(limited_search 1 "VSIM_CONSTRAINT_SEARCH_EXHAUSTED .*limited_search.sv:3")
reject(bad_iterator "class C; rand int a[4]; constraint k {a.sum() with (item.index%0)==3;} endclass"
  "if(c.randomize()) $stop;" "VSIM_UNSUPPORTED")
reject(variable_iterator "class C; rand int a[]; constraint k {a.size() inside {[1:4]}; a.sum() with (item.index)==3;} endclass"
  "if(c.randomize()) $stop;" "VSIM_UNSUPPORTED")

# Several predicates must see the same candidate. The checks use direct
# loops, including a frozen illegal bound that must prevent all commits.
file(WRITE "${root}/joint.sv" [=[
class C;
  rand int a[8];
  rand int b[5];
  constraint joint {
    foreach(a[i]) a[i] inside {[1:10]};
    a.sum() with ((item.index%2 != 0) ? item : -item) >= -4;
    a.sum() with ((item.index%2 != 0) ? item : -item) <= 4;
    a.sum() with ((item.index<4) ? item : 0) <= a.sum() with ((item.index>=4) ? item : 0);
    a.sum() with (item) >= 28;
    foreach(b[j]) b[j] inside {[0:j*3]};
    b.sum() with ((item>=0 && item<=item.index*3) ? item : 0) <= 16;
    b.sum() with ((item.index==0 || item.index==4) ? item : 0) >= 1;
  }
endclass
module t;
  C c;
  int i, diff, low, high, total, saved, varied;
  initial begin
    c=new; c.srandom(2238);
    repeat(256) begin
      if(!c.randomize()) $stop;
      diff=0; low=0; high=0; total=0;
      for(i=0;i<8;i++) begin
        if(c.a[i]<1 || c.a[i]>10) $stop;
        if(i%2) diff+=c.a[i]; else diff-=c.a[i];
        if(i<4) low+=c.a[i]; else high+=c.a[i];
      end
      for(i=0;i<5;i++) begin
        if(c.b[i]<0 || c.b[i]>i*3) $stop;
        total+=c.b[i];
      end
      if(diff < -4 || diff>4 || low>high || low+high<28 || total>16 || c.b[4]==0) $stop;
      if(saved!=c.a[0]) varied++;
      saved=c.a[0];
    end
    if(varied<2) $stop;
    c.b.rand_mode(0);
    c.b[0]=1;
    if(c.randomize() || c.a[0]!=saved || c.b[0]!=1) $stop;
    $display("joint 256");
    $finish;
  end
endmodule
]=])
simulate(joint 0 "^joint 256\n$")
reject(foreign_bound "class C; rand int a[3]; rand int j; constraint k {foreach(a[i]) a[i] inside {[0:j*2]};} endclass"
  "if(c.randomize()) $stop;" "VSIM_UNSUPPORTED")
reject(other_fold "class C; rand int a[3], b[3]; constraint k {a.sum() with (item) <= b.sum() with (item);} endclass"
  "if(c.randomize()) $stop;" "VSIM_UNSUPPORTED")
reject(bound_overflow "class C; rand int a[4]; constraint k {foreach(a[i]) a[i] inside {[0:i*1000000000]};} endclass"
  "if(c.randomize()) $stop;" "VSIM_UNSUPPORTED")

# Construct multiplicities over small domains. Verify the resulting
# histogram independently, including frozen arrays and exhausted keys.
file(WRITE "${root}/occurrences.sv" [=[
class Count;
  rand bit [2:0] a[6];
  rand bit [2:0] target;
  constraint c {
    a.sum() with (int'(item == target)) == 2;
    foreach(a[i]) a[i] != target -> a.sum() with (int'(item == a[i])) == 1;
  }
endclass
class TooMany;
  rand bit [1:0] a[6];
  rand bit [1:0] target;
  constraint c {
    a.sum() with (int'(item == target)) == 2;
    foreach(a[i]) a[i] != target -> a.sum() with (int'(item == a[i])) == 1;
  }
endclass
class Masked;
  rand bit [7:0] a[5];
  rand bit [7:0] b[4];
  rand bit [3:0] c[3];
  constraint k {
    a.and() with (item & 8'hF0) == 8'h50;
    (b.or() with (item & 8'h0F)) == 8'h06;
    b.sum() with (int'((item & 8'h02) != 0)) >= 1;
    c.product() with (item != 0 ? int'(item) : 1) <= 50;
    c.sum() with (int'(item != 0)) >= 2;
  }
endclass
module t;
  Count x;
  TooMany y;
  Masked z;
  int i, j, hits, prior, changes, p, nz, aa, bb;
  initial begin
    x=new; y=new; z=new;
    x.srandom(2238); z.srandom(938);
    y.target=3; y.a[0]=2;
    if(y.randomize() || y.target!=3 || y.a[0]!=2) $stop;
    repeat (256) begin
      if(!x.randomize() || !z.randomize()) $stop;
      hits=0; aa=255; bb=0; p=1; nz=0;
      for(i=0;i<6;i++) begin
        if(x.a[i]==x.target) hits++;
        else for(j=0;j<i;j++) if(x.a[j]==x.a[i]) $stop;
        if(i<5) aa=aa & z.a[i];
        if(i<4) bb=bb | z.b[i];
        if(i<3 && z.c[i]!=0) begin p*=z.c[i]; nz++; end
      end
      if(hits!=2 || (aa&240)!=80 || (bb&15)!=6 || p>50 || nz<2) $stop;
      if(prior!=x.target) changes++;
      prior=x.target;
    end
    if(changes<2) $stop;
    x.target.rand_mode(0); x.target=7;
    if(!x.randomize() || x.target!=7) $stop;
    x.a.rand_mode(0); x.target.rand_mode(1); x.target=0;
    if(!x.randomize() || x.target!=7) $stop;
    x.target.rand_mode(0); x.target=0;
    if(x.randomize() || x.target!=0) $stop;
    $display("occurrences 256");
    $finish;
  end
endmodule
]=])
simulate(occurrences 0 "^occurrences 256\n$")
reject(unbound_count "class C; rand byte a[4]; rand byte x; constraint k {foreach(a[i]) a[i]!=x -> a.sum() with (int'(item==a[j]))==1;} endclass"
  "if(c.randomize()) $stop;" "VSIM_UNSUPPORTED")
reject(mismatched_mask "class C; rand bit [7:0] a[4]; constraint k {a.and() with (item & 4'h3)==4'h1;} endclass"
  "if(c.randomize()) $stop;" "VSIM_UNSUPPORTED")
reject(unknown_mask "class C; rand bit [7:0] a[4]; constraint k {a.or() with (item & 8'hx1)==8'h01;} endclass"
  "if(c.randomize()) $stop;" "VSIM_UNSUPPORTED")

# Symbolic selection must honor disabled readers, arrays and indices.
file(WRITE "${root}/selection.sv" [=[
class Readback;
  rand bit [1:0] idx;
  rand bit [7:0] value;
  rand bit [7:0] data[4];
  constraint match_c {solve idx before value; value==data[idx];
    foreach(data[i]) data[i] inside {[8'd10:8'd50]};}
endclass
class Offset;
  rand int q[$];
  rand int pos;
  function new; q='{5{17}}; endfunction
  constraint k {pos inside {[0:4]}; q[pos]==pos+3;
                foreach(q[i]) q[i] inside {[1:127]};}
endclass
module t;
  Readback x;
  Offset y;
  int seen, hits, i;
  initial begin
    x=new; y=new;
    x.srandom(2238); y.srandom(112);
    if(y.q.size()!=5 || y.q[4]!=17) $stop;
    repeat(256) begin
      if(!x.randomize() || !y.randomize()) $stop;
      if(x.data[x.idx]!=x.value || y.q[y.pos]!=y.pos+3) $stop;
      for(i=0;i<4;i++) if(x.data[i]<10 || x.data[i]>50) $stop;
      for(i=0;i<5;i++) if(y.q[i]<1 || y.q[i]>127) $stop;
      seen |= 1<<x.idx; hits |= 1<<y.pos;
    end
    if(seen!=15 || hits!=31) $stop;
    x.value.rand_mode(0); x.value=48;
    x.idx.rand_mode(0); x.idx=2;
    if(!x.randomize() || x.idx!=2 || x.data[2]!=48) $stop;
    x.value=51;
    if(x.randomize() || x.data[2]!=48) $stop;
    x.data.rand_mode(0); x.idx.rand_mode(1); x.value=33;
    x.data[0]=11; x.data[1]=33; x.data[2]=20; x.data[3]=15;
    if(!x.randomize() || x.idx!=1) $stop;
    x.value=34;
    if(x.randomize() || x.idx!=1 || x.data[1]!=33) $stop;
    x.value.rand_mode(1);
    if(!x.randomize() || x.value!=x.data[x.idx]) $stop;
    y.q.rand_mode(0); y.q='{5{6}};
    if(!y.randomize() || y.pos!=3) $stop;
    y.pos.rand_mode(0); y.pos=0;
    if(y.randomize() || y.pos!=0 || y.q[0]!=6) $stop;
    $display("selection 256");
    $finish;
  end
endmodule
]=])
simulate(selection 0 "^selection 256\n$")
reject(reverse_order "class C; rand bit a[2]; rand bit i,x; constraint k {solve x before i; a[i]==x;} endclass"
  "if(c.randomize()) $stop;" "VSIM_UNSUPPORTED")
reject(wide_index "class C; rand bit a[2]; rand bit [1:0] i; rand bit x; constraint k {a[i]==x;} endclass"
  "if(c.randomize()) $stop;" "VSIM_UNSUPPORTED")
reject(shared_index "class C; rand bit a[2],b[2]; rand bit i,x,y; constraint k {a[i]==x; b[i]==y;} endclass"
  "if(c.randomize()) $stop;" "VSIM_UNSUPPORTED")

# Wide draws exercise all limbs and compare full values for frozen fields.
file(WRITE "${root}/wide_draw.sv" [=[
class WideData;
  rand bit [129:0] a[3];
  rand bit [65:0] q[$];
  constraint exact { a[1] == 27; q[0] == 5; }
endclass
class Conflict;
  rand bit [66:0] a[2];
  constraint both { a[0] == 1; a[0] == 2; }
endclass
module t;
  WideData x, y;
  Conflict z;
  bit [129:0] seen;
  bit [65:0] qseen;
  string state;
  initial begin
    x=new; y=new; z=new;
    x.srandom(8137); y.srandom(8137);
    state=x.get_randstate();
    if (x.randomize() || state!=x.get_randstate()) $stop;
    x.q = '{3{66'h20000000000000001}};
    y.q = '{3{66'h20000000000000001}};
    if ($sformatf("%p",x.q) != "'{'h20000000000000001, 'h20000000000000001, 'h20000000000000001}") $stop;
    repeat(128) begin
      if (!x.randomize() || !y.randomize()) $stop;
      if (x.a[0]!=y.a[0] || x.a[1]!=27 || x.q[0]!=5) $stop;
      seen |= x.a[0];
      qseen |= x.q[1];
      if (x.q[1]!=y.q[1]) $stop;
    end
    if (qseen != {66{1'b1}}) $stop;
    if (seen != {130{1'b1}}) $stop;
    x.a.rand_mode(0);
    x.a[1]=130'h10000000000000000000000000000001b;
    state=x.get_randstate();
    if (x.randomize() || state!=x.get_randstate()) $stop;
    if (x.a[1]!=130'h10000000000000000000000000000001b) $stop;
    z.a[0]=9;
    if (z.randomize() || z.a[0]!=9) $stop;
    $display("wide draws 128");
    $finish;
  end
endmodule
]=])
simulate(wide_draw 0 "^wide draws 128\n$")
reject(wide_range "class C; rand bit [65:0] q[$]; constraint k { q[0]<5; } endclass"
  "if(c.randomize()) $stop;" "RAND_DOMAIN")
file(WRITE "${root}/wide_shape.sv" [=[
class C; rand bit [65:0] q[2:1]; endclass
module t;
  C c; bit [65:0] seen;
  initial begin
    c=new;
    repeat (40) begin
      if (!c.randomize()) $stop;
      seen |= c.q[1] & c.q[2];
    end
    if (seen != {66{1'b1}}) $stop;
    $display("wide shape 40");
    $finish;
  end
endmodule
]=])
simulate(wide_shape 0 "^wide shape 40\n$")

# Different range lengths distinguish := from :/ even at equal weights.
file(WRITE "${root}/distribution.sv" [=[
class Packet;
  rand bit [3:0] x;
  int a, b;
  constraint weights { x dist { 0 := a, [1:3] :/ b, 4 := 0 }; }
endclass
class PerValue;
  rand bit [3:0] x;
  constraint weights { x dist { 0, [1:3] := 1 }; }
endclass
module t;
  Packet p;
  PerValue q;
  int shared, each_count;
  string saved;
  initial begin
    p=new; q=new;
    p.srandom(2238); q.srandom(2238);
    p.a=1; p.b=1;
    repeat (8000) begin
      if (!p.randomize() || !q.randomize()) $stop;
      if (p.x > 3 || q.x > 3) $stop;
      if (!p.x) shared++;
      if (!q.x) each_count++;
    end
    if (shared<3700 || shared>4300 || each_count<1700 || each_count>2300) $stop;
    p.b=0;
    if (!p.randomize() || p.x!=0) $stop;
    p.x.rand_mode(0);
    p.a=0; p.b=1;
    saved=p.get_randstate();
    if (p.randomize() || p.x!=0 || saved!=p.get_randstate()) $stop;
    p.x=3;
    if (!p.randomize() || p.x!=3 || saved!=p.get_randstate()) $stop;
    p.x.rand_mode(1);
    p.b=0;
    if (!p.randomize() || saved==p.get_randstate()) $stop;
    $display("distribution 8000");
    $finish;
  end
endmodule
]=])
simulate(distribution 0 "^distribution 8000\n$")
reject(dist_overlap "class C; rand bit [3:0] x; constraint d { x dist {[0:2]:=2, 2:=1}; } endclass"
  "if(c.randomize()) $stop;" "RAND_DOMAIN")
reject(dist_huge "class C; rand bit [3:0] x; constraint d { x dist {17:=1}; } endclass"
  "if(c.randomize()) $stop;" "RAND_DOMAIN")
reject(dist_randw "class C; rand bit [3:0] x; constraint d { x dist {1:=x}; } endclass"
  "if(c.randomize()) $stop;" "RAND_DOMAIN")
reject(dist_mixed "class C; rand bit [3:0] x; constraint d { x dist {1,2}; x>1; } endclass"
  "if(c.randomize()) $stop;" "RAND_OPAQUE")

# A negative runtime weight must not turn into either a huge unsigned
# probability or an all-zero compatibility draw.
file(WRITE "${root}/dist_negative.sv" [=[
class Packet;
  rand bit [3:0] x;
  int weight;
  constraint d { x dist { 1 := weight, 2 := 1 }; }
endclass
module t;
  Packet p;
  initial begin
    p=new;
    p.weight=-1;
    if (p.randomize()) $stop;
    $finish;
  end
endmodule
]=])
simulate(dist_negative 1 "VSIM_INVALID_DIST_WEIGHT")

# Distinct element draws, signed comparisons and per-call live bounds.
file(WRITE "${root}/dist_range.sv" [=[
class Group;
  rand bit [3:0] a[4];
  int hi;
  constraint group_c { foreach(a[i]) a[i] dist {0 := 1, [1:hi] :/ 1}; }
endclass
class SignedRange;
  rand int x;
  constraint neg { x dist {[-9:-1]}; }
endclass
module t;
  Group g;
  SignedRange s;
  string state;
  int zero, diverged, lo, top;
  initial begin
    g=new; s=new;
    g.srandom(8137); s.srandom(2238);
    g.hi=3;
    repeat (4000) begin
      if (!g.randomize() || !s.randomize()) $stop;
      if (s.x < -9 || s.x > -1) $stop;
      if (s.x == -9) lo++;
      if (s.x == -1) top++;
      foreach (g.a[i]) begin
        if (g.a[i]>3) $stop;
        if (!g.a[i]) zero++;
      end
      if (g.a[0]!=g.a[3]) diverged++;
    end
    if (zero<7500 || zero>8500 || diverged<1000 || lo<300 || top<300) $stop;
    g.hi=1;
    repeat (100) begin
      if (!g.randomize()) $stop;
      foreach (g.a[i]) if (g.a[i]>1) $stop;
    end
    g.a.rand_mode(0);
    state=g.get_randstate();
    if (!g.randomize() || state!=g.get_randstate()) $stop;
    g.a[3]=12;
    if (g.randomize() || state!=g.get_randstate() || g.a[3]!=12) $stop;
    s.x.rand_mode(0);
    if (!s.randomize()) $stop;
    $display("range 4000");
    $finish;
  end
endmodule
]=])
simulate(dist_range 0 "^range 4000\n$")
reject(dist_bad_iterator "class C; rand int a[4]; constraint d { foreach(a[i]) a[j] dist {1,2}; } endclass"
  "if(c.randomize()) $stop;" "RAND_OPAQUE")
reject(dist_unsigned_negative "class C; rand bit [3:0] x; constraint d { x dist {[-3:2]}; } endclass"
  "if(c.randomize()) $stop;" "RAND_DOMAIN")
reject(dist_random_bound "class C; rand int x,hi; constraint d { x dist {[0:hi]}; } endclass"
  "if(c.randomize()) $stop;" "RAND_DOMAIN")

# A stale or independently redrawn weight loses the strong correlation.
file(WRITE "${root}/joint.sv" [=[
module t;
 class C;
   rand int unsigned a[4];
   rand int unsigned w;
   constraint d { foreach(a[i]) a[i] dist {0 :/ w, [1:15] :/ 10}; }
   constraint bounds { w inside {1,100}; }
 endclass
 C c;
 int low,high,lzero,hzero;
 string state;
 initial begin
   c=new; c.srandom(22117);
   repeat(2000) begin
     if (!c.randomize()) $stop;
     if (c.w==1) low++; else if (c.w==100) high++; else $stop;
     foreach(c.a[i]) begin
       if (c.a[i]>15) $stop;
       if (!c.a[i]) begin
         if (c.w==1) lzero++; else hzero++;
       end
     end
   end
   if (low<850 || high<850 || lzero<150 || lzero>600 || hzero<2900) $stop;
   c.a.rand_mode(0);
   c.a[2]=16;
   state=c.get_randstate();
   if (c.randomize() || c.get_randstate()!=state || c.a[2]!=16) $stop;
   c.a[2]=0;
   c.w.rand_mode(0);
   c.w=0;
   if (c.randomize() || c.get_randstate()!=state || c.w!=0) $stop;
   c.w=100;
   if (!c.randomize() || c.get_randstate()!=state) $stop;
   $display("joint 2000");
   $finish;
 end
endmodule
]=])
simulate(joint 0 "^joint 2000\n$")
reject(zero_weight_dependency "class C; rand int a[4],w; constraint b { w inside {[0:10]}; } constraint d { foreach(a[i]) a[i] dist {0 := w, 1}; } endclass"
       "if (!c.randomize()) $stop;" "RAND_")
reject(array_and_dist "class C; rand int a[4]; constraint b { foreach(a[i]) a[i]>1; } constraint d { foreach(a[i]) a[i] dist {0,1}; } endclass"
       "if (!c.randomize()) $stop;" "RAND_")

# The selector follows the target in declaration order.
file(WRITE "${root}/conditional.sv" [=[
module t;
 class C;
   rand bit [7:0] x;
   rand bit mode;
   constraint d {
     if(mode) x dist {0:=1,255:=9};
     else x dist {0:=9,255:=1};
   }
 endclass
 C c;
 int yes,no,correct;
 string state;
 initial begin
   c=new; c.srandom(82411);
   repeat(4000) begin
     if (!c.randomize()) $stop;
     if (c.x!=0 && c.x!=255) $stop;
     if (c.mode) yes++; else no++;
     if ((c.mode && c.x==255) || (!c.mode && c.x==0)) correct++;
   end
   if (yes<1700 || no<1700 || correct<3400 || correct>3800) $stop;
   c.x.rand_mode(0);
   c.x=2;
   state=c.get_randstate();
   if (c.randomize() || state!=c.get_randstate()) $stop;
   c.x=255;
   c.mode.rand_mode(0);
   if (!c.randomize() || state!=c.get_randstate()) $stop;
   $display("conditional 4000");
   $finish;
 end
endmodule
]=])
simulate(conditional 0 "^conditional 4000\n$")
reject(dist_support "class C; rand int x; rand bit m; constraint d { if(m) x dist {0}; else x dist {1}; } endclass"
       "if (!c.randomize()) $stop;" "RAND_OPAQUE")
reject(dist_guard_width "class C; rand int x,m; constraint d { if(m) x dist {0}; else x dist {0}; } endclass"
       "if (!c.randomize()) $stop;" "RAND_DOMAIN")

# An inactive implication permits every value, even on a frozen array.
file(WRITE "${root}/guards.sv" [=[
module t;
 class C;
   rand bit [3:0] a[4];
   bit left,right;
   constraint rule { foreach(a[i]) left -> (right -> (a[i] dist {1,2})); }
 endclass
 C c;
 int outside,ones;
 string state;
 initial begin
   c=new; c.srandom(2167);
   for (int mode=0;mode<4;mode++) begin
     c.left=mode[0]; c.right=mode[1];
     outside=0; ones=0;
     repeat (256) begin
       if (!c.randomize()) $stop;
       foreach(c.a[i]) begin
         if (c.a[i]==1) ones++;
         if (c.a[i]!=1 && c.a[i]!=2) outside++;
       end
     end
     if (mode==3) begin
       if (outside!=0 || ones<400 || ones>624) $stop;
     end else if (outside<750) $stop;
   end
   c.a.rand_mode(0);
   c.a[1]=15;
   state=c.get_randstate();
   if (c.randomize() || state!=c.get_randstate()) $stop;
   c.left=0;
   if (!c.randomize() || state!=c.get_randstate() || c.a[1]!=15) $stop;
   $display("guards 1024");
   $finish;
 end
endmodule
]=])
simulate(guards 0 "^guards 1024\n$")
reject(dist_rand_gate "class C; rand int a[4]; rand bit g; constraint d { foreach(a[i]) g -> a[i] dist {1}; } endclass"
       "if (!c.randomize()) $stop;" "RAND_DOMAIN")
reject(dist_captured_gate "class C; rand int a[4]; constraint d { foreach(a[i]) i -> a[i] dist {1}; } endclass"
       "if (!c.randomize()) $stop;" "RAND_OPAQUE")
