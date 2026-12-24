# VSIM-M10-COMPAT-001. Inspect artifacts and process behavior separately.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
function(build_model id source)
  file(WRITE "${root}/${id}.sv" "module t; ${source} endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --binary --top t --prefix Vprobe -O3
    --Mdir "${root}/${id}" ${ARGN} "${root}/${id}.sv"
    RESULT_VARIABLE result ERROR_VARIABLE err TIMEOUT 1200)
  if(NOT result STREQUAL "0" OR NOT EXISTS "${root}/${id}/Vprobe${EXT}")
    message(FATAL_ERROR "${id} did not build a binary: ${result} ${err}")
  endif()
endfunction()

function(run_model id exit_code expected)
  execute_process(COMMAND "${root}/${id}/Vprobe${EXT}" ${ARGN} TIMEOUT 120
    RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT result STREQUAL "${exit_code}" OR NOT out STREQUAL "${expected}" OR NOT err STREQUAL "")
    message(FATAL_ERROR "${id} unexpected result: ${result} [${out}] [${err}]")
  endif()
endfunction()

# VSIM-M10-QUAL-022. Four-state output and literal width have separate oracles.
build_model(xz_digits [=[  logic [7:0] v;
  logic [7:0] a,b,c,d;
  initial begin
    v=8'b10xz_zzzz;
    $display("%b %h %o %0d",v,v,v,v);
    $display("%h %h %h %h",4'bxxxx,4'bzzzz,4'b1z00,4'b0xzz);
    $display("%0d %0d %0d %0d",4'bxxxx,4'bzzzz,4'b0zz0,4'bx0zz);
    $display("%0h %0b %h %o",8'b0000_xxxx,8'b0000_00z1,5'bz_0000,5'bxx_111);
    $display("%h %b",68'hz1234_5678_9abc_defx,65'bx);
    a=4'bx1; b=4'sbz0; c=4'bz; d=4'sbx;
    $display("%b %b %b %b",a,b,c,d);
    $write("%b %b %b %b\n",8'bx1,8'hz,8'o?,8'dx);
    $finish;
  end
]=] --4state)
run_model(xz_digits 0 "10xzzzzz Xz 2Xz X\nx z Z X\nx z Z X\nx z1 z0 x7\nz123456789abcdefx xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\n0000xxx1 zzzzzzz0 0000zzzz xxxxxxxx\nxxxxxxx1 zzzzzzzz zzzzzzzz xxxxxxxx\n")

# VSIM-M10-QUAL-021. Check both operators, insertion order, keys and values.
build_model(map_identity [=[class Key; int tag; endclass
int a[int], b[int]; int x[Key], y[Key]; Key u,v;
Key p[int], q[int]; string names[string], copy[string];
initial begin
 if (!(a==b) || a!=b) $stop;
 a[1]=8; b[2]=8;
 if (a==b || !(a!=b)) $stop;
 a[2]=8; b[1]=8;
 if (a!==b) $stop;
 b[1]=7; if (a===b) $stop;
 names["x"]="cat"; copy["x"]="dog"; if (names==copy) $stop;
 copy["x"]="cat"; if (names!=copy) $stop;
 u=new; v=new; x[u]=4; y[v]=4;
 if (x==y || x.exists(v)) $stop;
 y.delete(v); y[u]=4; if (x!=y || !x.exists(u) || x[u]!=4) $stop;
 p[5]=u; q[5]=v; if (p==q) $stop;
 q[5]=u; if (p!=q) $stop;
 $display("maps match"); $finish;
end]=])
run_model(map_identity 0 "maps match\n")

# VSIM-M10-QUAL-020. Negative and absent keys, bounds, unchanged failure
# cursor and a missing-element read that must not grow the dictionary.
build_model(assoc_step [=[
int d[int]; int key; int rc; string s; int words[string];
initial begin
 key=8; rc=d.first(key); $display("%0d %0d",rc,key);
 d[-5]=1; d[2]=2; d[9]=3;
 rc=d.first(key); $display("%0d %0d",rc,key);
 rc=d.next(key); $display("%0d %0d",rc,key);
 key=6; rc=d.prev(key); $display("%0d %0d",rc,key);
 rc=d.last(key); rc=d.next(key); $display("%0d %0d %0d %0d",rc,key,d[11],d.num());
 if (d.num()!=3 || d.exists(11)) $stop;
 words["b"]=2; words["a"]=1;
 rc=words.first(s); $display("%0d %s",rc,s);
 rc=words.next(s); $display("%0d %s",rc,s);
 rc=words.prev(s); $display("%0d %s",rc,s);
 rc=words.prev(s); $display("%0d %s",rc,s);
 rc=words.last(s); $display("%0d %s",rc,s);
 $finish;
end
]=])
run_model(assoc_step 0 "0 8\n1 -5\n1 2\n1 2\n0 9 0 3\n1 a\n1 b\n1 a\n0 a\n1 b\n")

# VSIM-M10-QUAL-019. Both parent views share the same concrete state.
build_model(interface_dispatch [=[
interface class I; pure virtual function int f(); endclass
interface class J; pure virtual function int g(); endclass
interface class K extends I,J; endclass
class Base; int n; endclass
class C extends Base implements K;
 virtual function int f();return n+2;endfunction
 virtual function int g();return n+3;endfunction
endclass
class D extends C; virtual function int f();return n+9;endfunction endclass
C c; D d; K k; I i; J j;
initial begin
 d=new; d.n=4; c=d; k=c; i=k; j=k;
 $display("%0d %0d %0d",i.f(),j.g(),k.f()); $finish;
end
]=])
run_model(interface_dispatch 0 "13 7 13\n")

# VSIM-M10-QUAL-018. Constructor selection is independent of handle type.
build_model(typed_new [=[class Base;
  int v;
  function new(int x=3); v=x; endfunction
endclass
class Child extends Base;
  function new(int x=42); v=x; endfunction
endclass
Base a,b,c;
Child d;
initial begin
  a=Child::new;
  b=Child::new(17);
  c=new;
  d=new;
  $display("%0d %0d %0d %0d",a.v,b.v,c.v,d.v);
  $finish;
end]=])
run_model(typed_new 0 "42 17 3 42\n")

build_model(timed [=[initial begin
  if (!$test$plusargs("run")) $fatal;
  #2 $display("time=%0d", $time);
  $finish;
end
final $display("final");]=])
run_model(timed 0 "time=2\nfinal\n" +run)
if(UNIX AND EXISTS "/usr/bin/true")
  # A mock compiler exits successfully without creating anything. The old
  # executable must survive and must not be reported as the new build.
  file(SHA256 "${root}/timed/Vprobe${EXT}" previous)
  execute_process(COMMAND "${CMAKE_COMMAND}" -E env VELOSIM_CXX=/usr/bin/true
    "${CC_MODEL}" --binary --top t --prefix Vprobe --Mdir "${root}/timed" "${root}/timed.sv"
    RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 120)
  file(SHA256 "${root}/timed/Vprobe${EXT}" retained)
  if(NOT result STREQUAL "1" OR NOT err MATCHES "VSIM_BUILD_OUTPUT" OR
      NOT out STREQUAL "" OR NOT previous STREQUAL retained)
    message(FATAL_ERROR "Stale binary accepted or overwritten: ${result} ${out} ${err}")
  endif()
endif()
set(checks [=[initial begin
  $assertoff;
  assert (1) $display("disabled pass");
  assert (0) else $display("disabled fail");
  $asserton;
  assert (0);
  $display("after");
  $finish;
end]=])
build_model(checks "${checks}" --assert)
# The implied $stop ends the process, so "after" never prints.
execute_process(COMMAND "${root}/checks/Vprobe${EXT}" TIMEOUT 120
  RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
string(REGEX REPLACE ": [^\n]*[/\\\\]checks\\.sv:" ": checks.sv:" out "${out}")
if(NOT result STREQUAL "1" OR NOT err STREQUAL "" OR NOT out STREQUAL
   "[0] %Error: checks.sv:6: Assertion failed in t: 'assert' failed.\n%Error: checks.sv:6: Verilog $stop\nAborting...\n")
  message(FATAL_ERROR "checks unexpected result: ${result} [${out}] [${err}]")
endif()
build_model(disabled "${checks}" --no-assert)
run_model(disabled 0 "after\n")
execute_process(COMMAND "${CC_MODEL}" --main --top t --Mdir "${root}/emit" "${root}/timed.sv"
  RESULT_VARIABLE result TIMEOUT 120)
if(NOT result STREQUAL "0" OR NOT EXISTS "${root}/emit/Vt__main.cpp" OR EXISTS "${root}/emit/Vt${EXT}")
  message(FATAL_ERROR "--main must emit source only")
endif()
# VSIM-M10-COMPAT-002. Reverse declaration order puts consumers first
# in the signal table. Sampling must still follow the active source chain.
build_model(chain [=[logic [7:0] sink, middle, src;
initial begin
  src = 1;
  force sink = middle;
  force middle = src;
  src = 42;
  #1 $display("chain=%0d", sink);
  src <= 201;
  #1 $display("nba=%0d", sink);
  release middle;
  src = 19;
  #1 $display("held=%0d", sink);
  middle = 8;
  #1 $display("written=%0d", sink);
  $finish;
end]=])
run_model(chain 0 "chain=42\nnba=201\nheld=201\nwritten=8\n")

# VSIM-M10-QUAL-013. No other declaration should enable container helpers.
build_model(reductions [=[  bit [3:0] data[1:0];
  initial begin
    data[0] = 5;
    data[1] = 3;
    $display("bare=%0d,%0d,%0d,%0d,%0d",data.or,data.and,data.xor,data.sum,data.product);
    $display("call=%0d,%0d,%0d,%0d,%0d",data.or(),data.and(),data.xor(),data.sum(),data.product());
    $finish;
  end]=])
run_model(reductions 0 "bare=7,1,6,8,15\ncall=7,1,6,8,15\n")

# Keep class declarations in compilation-unit scope.
foreach(id handles copyout)
  execute_process(COMMAND "${CC_MODEL}" --binary --top t --prefix Vprobe -O3
    --Mdir "${root}/${id}" "${CMAKE_CURRENT_LIST_DIR}/class_${id}.sv"
    RESULT_VARIABLE result ERROR_VARIABLE err TIMEOUT 1200)
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "${id} build failed: ${result} ${err}")
  endif()
endforeach()
run_model(handles 0 "alias=42,42\nright=23\nleft=42\nnull\narray=10,11\n")
run_model(copyout 0 "stored=13,13,57,57\n")
execute_process(COMMAND "${root}/copyout/Vprobe${EXT}" +badcast TIMEOUT 120
  RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT result STREQUAL "1" OR NOT err MATCHES "VSIM_CAST_FAILED .*class_copyout.sv:[0-9]+" OR
   NOT out STREQUAL "stored=13,13,57,57\n")
  message(FATAL_ERROR "Failed task cast must report an error and retain the old value: ${result} ${out} ${err}")
endif()

# VSIM-M10-QUAL-023. Check observable side effects as well as truth values.
build_model(lazy_logic [=[
  int calls;
  logic result;
  function automatic logic tick(input logic v);
    calls = calls + 1;
    return v;
  endfunction
  initial begin
    calls=0;
    result=1'b0 && tick(1);
    $display("%0d %b", calls, result);
    result=1'b1 || tick(0);
    $display("%0d %b", calls, result);
    result=1'b1 ? tick(1) : tick(0);
    $display("%0d %b", calls, result);
    result=1'b0 ? tick(1) : tick(0);
    $display("%0d %b", calls, result);
    result=1'bx && tick(0);
    $display("%0d %b", calls, result);
    result=1'bz || tick(1);
    $display("%0d %b", calls, result);
    result=1'bx ? tick(1) : tick(0);
    $display("%0d %b", calls, result);
    $finish;
  end
]=] --4state)
run_model(lazy_logic 0 "0 0\n0 1\n1 1\n2 0\n3 0\n4 1\n6 x\n")

# VSIM-M10-QUAL-024. Check both failure status and the complete message.
# Keep the failing call in a function so unwinding must reach the caller.
build_model(diag_fatal [=[function automatic logic trap();
  $fatal(1, "bad=%b", 4'b10xz);
  return 1;
endfunction
logic v;
initial begin
  v = 0 && trap();
  $display("skipped=%b", v);
  v = 1'bx && trap();
  $display("unreachable");
end
]=] --4state)
build_model(diag_stop [=[initial begin
  $stop;
  $display("unreachable");
end
]=] --4state)
build_model(diag_error [=[initial begin
  $error("bad=%h", 4'bzzzz);
  $display("continued");
  $finish;
end
]=] --4state)

# Match only the variable directory prefix, keeping the source line exact.
foreach(id IN ITEMS diag_fatal diag_stop diag_error)
  execute_process(COMMAND "${root}/${id}/Vprobe${EXT}" TIMEOUT 120
    RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
  string(REGEX REPLACE ": [^\n]*[/\\\\]${id}\\.sv:" ": ${id}.sv:" out "${out}")
  set(diag_fatal "skipped=0\nbad=10xz\n%Fatal: diag_fatal.sv:2: Verilog $fatal\n")
  set(diag_stop "%Error: diag_stop.sv:2: Verilog $stop\n")
  set(diag_error "bad=z\n%Error: diag_error.sv:2: Verilog $error\ncontinued\n")
  if(NOT result STREQUAL "1" OR NOT out STREQUAL "${${id}}" OR NOT err STREQUAL "")
    message(FATAL_ERROR "${id} unexpected result: ${result} [${out}] [${err}]")
  endif()
endforeach()

# VSIM-M10-QUAL-042. Unknowns cannot alias address zero. Evaluate
# selectors exactly once even when another dimension is out of bounds.
build_model(unknown_axis [=[logic [7:0] a[2][3];
  logic [3:0] key;
  initial begin
    a[0][0]=21;
    key='x;
    a[0][key]=4;
    $display("%0h %0d", a[0][key], a[0][0]);
    key='z;
    a[key][0]=6;
    $display("%0h %0d", a[key][0], a[0][0]);
    $finish;
  end
]=] --4state)
run_model(unknown_axis 0 "xx 21\nxx 21\n")
build_model(axis_calls [=[int a[2][3];
  int calls;
  function automatic int col();
    ++calls;
    return 1;
  endfunction
  initial begin
    calls=0;
    a[0][col()]=21;
    a[3][col()]=4;
    $display("%0d %0d",a[0][1],calls);
    $finish;
  end
]=])
run_model(axis_calls 0 "21 2\n")

# Known coordinates fold directly, but literal X still uses the four-state oracle.
build_model(literal_axis [=[logic [7:0] a[2][-2:0];
  initial begin
    a[1][-1] = 33;
    a[0][1] = 44;
    a[0][2] = 55;
    $display("%0d %0h %0h", a[1][-1], a[0][2], a[1][2'bxx]);
    $finish;
  end
]=] --4state)
run_model(literal_axis 0 "33 xx xx\n")
