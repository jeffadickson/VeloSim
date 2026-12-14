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
  execute_process(COMMAND "${root}/${id}/Vprobe${EXT}" TIMEOUT 5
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
execute_process(COMMAND "${root}/dynamic/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 10)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "copy checked\n" OR NOT err STREQUAL "")
  message(FATAL_ERROR "dynamic copy ${rc} [${out}] [${err}]")
endif()
