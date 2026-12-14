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
