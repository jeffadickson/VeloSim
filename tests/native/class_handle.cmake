# A null handle is legal as a value and for static access. Instance use
# must halt with a source location, never crash or print the sentinel.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
function(probe id stmt failed)
  file(WRITE "${root}/${id}.sv" "class C;
  int x;
  static int count;
  function int value(); return x; endfunction
endclass
module t;
  C c;
  initial begin
    ${stmt}
    $display(\"sentinel\");
    $finish;
  end
endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --binary --top t --prefix Vprobe -O3
    --Mdir "${root}/${id}" "${root}/${id}.sv"
    RESULT_VARIABLE result ERROR_VARIABLE err TIMEOUT 120)
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "${id} build: ${result} ${err}")
  endif()
  execute_process(COMMAND "${root}/${id}/Vprobe${EXT}" TIMEOUT 30
    RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(failed)
    if(NOT status STREQUAL "1" OR NOT out STREQUAL "" OR
       NOT err MATCHES "%Error: .*[/\\\\]${id}.sv:9: Null pointer dereferenced\nAborting...\n$")
      message(FATAL_ERROR "${id} null diagnostic: ${status} [${out}] [${err}]")
    endif()
  elseif(NOT status STREQUAL "0" OR NOT out STREQUAL "sentinel\n" OR NOT err STREQUAL "")
    message(FATAL_ERROR "${id} valid reference: ${status} [${out}] [${err}]")
  endif()
endfunction()
probe(write "c.x = 4;" TRUE)
probe(copy "c = new c;" TRUE)
probe(clone "C d; c = new; c.x = 7; d = new c; c.x = 8; if (d.x != 7 || c == d) $stop;" FALSE)
probe(method "if (c.value()) $stop;" TRUE)
probe(valid "if (c != null) $stop; c.count = 3; c = new; c.x = 5; if (c.value() != 5 || c.count != 3) $stop;" FALSE)

# Copy the runtime subtype without rerunning initialization. Scalar
# members are independent and nested class handles stay shared.
file(WRITE "${root}/dynamic.sv" [=[
class Link; int x; endclass
class Base;
  static int built;
  int value;
  Link link;
  function new(); built++; link=new; endfunction
  virtual function int tag(); return 1; endfunction
endclass
class Child extends Base;
  int extra;
  virtual function int tag(); return 2; endfunction
endclass
class Grand extends Child;
  virtual function int tag(); return 3; endfunction
endclass
module t;
  Base b,copy; Child c,second; Grand g;
  initial begin
    g=new; g.extra=51; g.value=4; g.link.x=2; b=g;
    copy=new b;
    if(copy==b || copy.tag()!=3 || copy.value!=4) $stop;
    if(!$cast(c,copy)) $stop;
    if(c.extra!=51 || c.built!=1) $stop;
    c.value=3; c.extra=19; c.link.x=7;
    if(g.value!=4 || g.extra!=51 || g.link.x!=7) $stop;
    second=new c;
    if(second==c || second.tag()!=3 || second.extra!=19 || second.built!=1) $stop;
    $display("copy checked");
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --Mdir "${root}/dynamic"
  "${root}/dynamic.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "dynamic copy build ${rc} [${err}]")
endif()
execute_process(COMMAND "${root}/dynamic/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "copy checked\n" OR NOT err STREQUAL "")
  message(FATAL_ERROR "dynamic copy ${rc} [${out}] [${err}]")
endif()

# One base traversal per allocation. Derived initializers observe the
# already constructed base, then the user's constructor body runs.
file(WRITE "${root}/chain.sv" [=[
class Root;
  static int calls;
  int x=1;
  function new(int n=3); calls++; x=n; endfunction
endclass
class Mid extends Root(5);
  int snapshot=x+1;
endclass
class Leaf extends Mid;
  int seen=snapshot+1;
  function new(int n); x+=n; endfunction
endclass
class Explicit extends Root;
  int snapshot=x+2;
  function new(int n); super.new(n+1); x++; endfunction
endclass
class Defaulted extends Root;
  function new(); endfunction
endclass
class Bare extends Root;
  function new(); super.new(); endfunction
endclass
module t;
  Leaf l; Explicit e; Defaulted d; Bare b;
  initial begin
    l=new(4);
    if(l.x!=9 || l.snapshot!=6 || l.seen!=7 || l.calls!=1) $stop;
    e=new(10);
    if(e.x!=12 || e.snapshot!=13 || e.calls!=2) $stop;
    d=new;
    if(d.x!=3 || d.calls!=3) $stop;
    b=new;
    if(b.x!=3 || b.calls!=4) $stop;
    $display("base calls %0d",b.calls);
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t --Mdir "${root}/chain"
  "${root}/chain.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "constructor chain build ${rc} [${err}]")
endif()
execute_process(COMMAND "${root}/chain/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "base calls 4\n" OR NOT err STREQUAL "")
  message(FATAL_ERROR "constructor chain ${rc} [${out}] [${err}]")
endif()

function(reject_ctor id form diagnostic)
  file(WRITE "${root}/${id}.sv" "class B; function new(int x); endfunction endclass
class C extends B${form} endclass
module t; C c; initial c=new; endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --cc --verilator-compat --top t --Mdir "${root}/${id}"
    "${root}/${id}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "${diagnostic}" OR NOT err MATCHES "${id}.sv:2:" OR EXISTS "${root}/${id}/Vt.h")
    message(FATAL_ERROR "${id} accepted invalid base constructor ${rc} [${err}]")
  endif()
endfunction()
reject_ctor(missing ";" "missing constructor argument")
reject_ctor(too_many "(1,2);" "too many constructor arguments")
reject_ctor(both "(1); function new(); super.new(2); endfunction" "both extends arguments")
reject_ctor(late "; function new(); $display(1); super.new(2); endfunction" "must be the first")
reject_ctor(named "(.x(1));" "VFE_UNSUPPORTED_CTOR_ARGUMENT")
reject_ctor(named_super "; function new(); super.new(.x(1)); endfunction" "VFE_UNSUPPORTED_CTOR_ARGUMENT")
