# A counter in each specialized class makes incorrect identity observable.
# The package task must also execute its body and narrow a longint output.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/ident.sv" [=[
interface Bus #(int unsigned W=16); endinterface
package lib;
 class Reader;
   int data;
   extern virtual task read(output int status,output longint value);
 endclass
 task Reader::read(output int status,output longint value);
   status=3;
   value=data;
 endtask
endpackage
class Item; endclass
class Tag #(type T=int); endclass
class Pool #(type T=int,type U=T);
 static int n;
 static function int inc(); return ++n; endfunction
endclass
class Nested #(type T=int,type V=Tag#(T));
 static int n;
 static function int inc(); return ++n; endfunction
endclass
module t;
 import lib::*;
 initial begin
   Reader r;
   int status, value;
   r=new;
   r.data=81;
   r.read(status,value);
   $display("%0d %0d",status,value);
   $display("%0d",Pool#(Item)::inc());
   $display("%0d",Pool#(Item,Item)::inc());
   $display("%0d",Pool#(Item,int)::inc());
   $display("%0d",Nested#(Item)::inc());
   $display("%0d",Nested#(Item,Tag#(Item))::inc());
   $display("%0d",Pool#(real)::inc());
   $display("%0d",Pool#(real,real)::inc());
   $display("%0d",Pool#(virtual Bus#(8),int)::inc());
   $display("%0d",Pool#(virtual Bus#(),int)::inc());
   $display("%0d",Pool#(virtual Bus#(16),int)::inc());
 end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --top t --Mdir "${root}/build"
  "${root}/ident.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "dependent types build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/build/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 10)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "3 81\n1\n2\n1\n1\n2\n1\n2\n1\n1\n2\n" OR NOT err STREQUAL "")
  message(FATAL_ERROR "dependent types output ${rc} [${out}] [${err}]")
endif()

foreach(mode IN ITEMS undeclared unknown_interface)
  if(mode STREQUAL "undeclared")
    set(source "package p; class C; endclass task C::absent(); endtask endpackage\nmodule t; import p::*; C c; endmodule")
    set(code "VFE_EXTERN")
  else()
    set(source "class C #(type T=int); endclass\nmodule t; C#(virtual Missing) c; endmodule")
    set(code "VFE_STATIC_TYPE")
  endif()
  file(WRITE "${root}/${mode}.sv" "${source}\n")
  execute_process(COMMAND "${CC_MODEL}" --cc --top t --Mdir "${root}/${mode}" "${root}/${mode}.sv"
    RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "${code} .*${mode}.sv:1 " OR EXISTS "${root}/${mode}/Vt.h")
    message(FATAL_ERROR "invalid binding ${mode} ${rc} ${err}")
  endif()
endforeach()

# Pass two different interface types through a relay. An ordinary port
# precedes the generic ports. Both reads and writes must reach the caller.
file(WRITE "${root}/forwarded.sv" [=[
interface Bus #(parameter int W=1);
  int value;
endinterface
interface Other;
  int result;
endinterface
module Leaf(input logic en, interface a, interface b);
  initial begin
    #1;
    if(!en || a.value!=17 || a.W!=5) $stop;
    b.result=a.value+3;
  end
endmodule
module Relay(interface x, interface y);
  Leaf l(1'b1,x,y);
endmodule
module t;
  Bus #(5) inst(); Other result();
  Relay r(.x(inst),.y(result));
  initial begin
    inst.value=17;
    #2;
    if(result.result!=20) $stop;
    $display("interface checked");
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --timing --verilator-compat --top t --Mdir "${root}/forwarded"
  "${root}/forwarded.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "interface build ${rc} [${err}]")
endif()
execute_process(COMMAND "${root}/forwarded/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 10)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "interface checked\n" OR NOT err STREQUAL "")
  message(FATAL_ERROR "interface forwarding ${rc} [${out}] [${err}]")
endif()

file(WRITE "${root}/denied.sv" [=[
interface Bus; int word; modport view(input word); endinterface
module Writer(interface.view p); initial p.word=3; endmodule
module t; Bus b(); Writer w(b); endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --cc --verilator-compat --top t --Mdir "${root}/denied"
  "${root}/denied.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VFE_MODPORT_INPUT_WRITE .*denied.sv:2 " OR EXISTS "${root}/denied/Vt.h")
  message(FATAL_ERROR "modport input write ${rc} [${err}]")
endif()

# The parent must observe every delayed reader. Leaving a child
# unexecuted must fail even if its own local checks never run.
execute_process(COMMAND "${CC_MODEL}" --binary --timing --verilator-compat --top t --Mdir "${root}/readers"
  "${CMAKE_CURRENT_LIST_DIR}/interface_readers.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "delayed reader build ${rc} [${err}]")
endif()
execute_process(COMMAND "${root}/readers/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 10)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "readers 113 3719 79\n" OR NOT err STREQUAL "")
  message(FATAL_ERROR "delayed reader checks ${rc} [${out}] [${err}]")
endif()

# Require separate side effects and function results on both forwarded instances.
execute_process(COMMAND "${CC_MODEL}" --binary --timing --verilator-compat --top t --Mdir "${root}/calls"
  "${CMAKE_CURRENT_LIST_DIR}/interface_calls.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "interface call build ${rc} [${err}]")
endif()
execute_process(COMMAND "${root}/calls/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 10)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "readback 12 25\n" OR NOT err STREQUAL "")
  message(FATAL_ERROR "interface call checks ${rc} [${out}] [${err}]")
endif()

# Width queries use declared class properties without evaluating the null handle.
execute_process(COMMAND "${CC_MODEL}" --binary --timing --verilator-compat --top t --Mdir "${root}/class_widths"
  "${CMAKE_CURRENT_LIST_DIR}/class_property_bits.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "class property width build ${rc} [${err}]")
endif()
execute_process(COMMAND "${root}/class_widths/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 10)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "widths 35 13 71\n" OR NOT err STREQUAL "")
  message(FATAL_ERROR "class property width checks ${rc} [${out}] [${err}]")
endif()
