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
    "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
  if(NOT rc STREQUAL "0")
    message(FATAL_ERROR "build ${name} ${rc} ${err}")
  endif()
  execute_process(COMMAND "${root}/${name}/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 10)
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
    "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "${pattern}" OR NOT err MATCHES "${name}.sv:2" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missed ${name} ${rc} [${err}]")
  endif()
endfunction()
set(plain "class C; rand byte x; endclass")
reject(inline "${plain}" "c.randomize() with {x==1; x==2;};" "VFE_UNSUPPORTED_INLINE_CONSTRAINT")
reject(inline_expr "${plain}" "if(c.randomize() with {x==1;}) $stop;" "VFE_UNSUPPORTED_INLINE_CONSTRAINT")
reject(base "class P;rand byte x;constraint bad {x==1;x==2;} endclass class C extends P; endclass" "if(c.randomize()) $stop;" "requires constraint solving")
reject(derived "${plain} class D extends C; constraint bad {x==2;} endclass" "if(c.randomize()) $stop;" "requires constraint solving")
reject(cyclic "class C; randc byte x; endclass" "if(c.randomize()) $stop;" "rand integral")
reject(selection "${plain}" "if(c.randomize(x)) $stop;" "randomization arguments")
reject(wide "class C; rand bit [64:0] x; endclass" "if(c.randomize()) $stop;" "rand integral")
reject(ordinary "class C; int x; endclass" "c.x.rand_mode(1);" "instance rand field")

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
