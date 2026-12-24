# Task output copy-back must preserve object identity and the inout
# counter. The function control also has an output and a return value.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/copy.sv" [=[
class Base;
 int value;
endclass
class Leaf extends Base;
endclass
class Channel #(type T=Base);
 T saved;
 task put(input T v); saved=v; endtask
 task label(output string s); s="returned"; endtask
 task get(output T v, inout int count); v=saved; count++; endtask
 function int peek(output int x); x=9; return x+2; endfunction
endclass
module t;
 initial begin
  Channel#(Leaf) q;
  Leaf src;
  Base dst;
  int visits,x,y;
  string msg;
  visits=6;
  q=new;
  src=new;
  src.value=37;
  q.put(src);
  q.get(dst,visits);
  src.value=42;
  y=q.peek(x);
  q.label(msg);
  $display("%s",msg);
  $display("%0d %0d %0d %0d",dst.value,visits,x,y);
 end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --top t --Mdir "${root}/build"
  "${root}/copy.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "task copy-back build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/build/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "returned\n42 7 9 11\n" OR NOT err STREQUAL "")
  message(FATAL_ERROR "task copy-back output ${rc} [${out}] [${err}]")
endif()

# Reject invalid outputs before native compilation. A silent dropped
# write could otherwise let the rest of the simulation report success.
foreach(mode IN ITEMS null downcast literal)
  set(dst "Base dst;")
  set(handle "dst")
  set(text_arg "text")
  if(mode STREQUAL "null")
    set(handle "null")
  elseif(mode STREQUAL "downcast")
    set(dst "Leaf dst;")
  else()
    set(text_arg "\"not writable\"")
  endif()
  file(WRITE "${root}/${mode}.sv" "class Base; endclass
class Leaf extends Base; endclass
class Source;
 task get(output Base item, output string s); item=new; s=\"ok\"; endtask
endclass
module t;
 initial begin
   Source q;
   string text;
   ${dst}
   q=new;
   q.get(${handle},${text_arg});
 end
endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --cc --top t --Mdir "${root}/${mode}" "${root}/${mode}.sv"
    RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*${mode}.sv:12:.*output requires"
     OR EXISTS "${root}/${mode}/Vt.h")
    message(FATAL_ERROR "output validation ${mode} ${rc} ${err}")
  endif()
endforeach()
