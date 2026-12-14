# Check actual data, including differing high bytes and unequal lengths.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/box.sv" [=[
class Box #(type T=int unsigned);
 T data;
 extern static function Box#(T) create(T value);
endclass
function Box#(Box::T) Box::create(T value);
 Box#(T) b=new();
 b.data=value;
 return b;
endfunction
module t;
 class Bank #(byte N=0);
   static int count;
   static function int bump(); return ++count; endfunction
 endclass
 initial begin
   Box#(string) a,b;
   Box#(int unsigned) number;
   string payload;
   payload="long-prefix-Atail";
   a=Box#(string)::create("Atail");
   b=Box#(string)::create("Btail");
   number=Box#(int unsigned)::create(73);
   $display("%s %s %0d",a.data,b.data,number.data);
   a=Box#(string)::create(payload);
   $display("%s %s",a.data,b.data);
   $display("%0d",Bank#(-1)::bump());
   $display("%0d",Bank#(255)::bump());
   $display("%0d",Bank#(0)::bump());
 end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --top t --Mdir "${root}/build"
  "${root}/box.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "specialized extern build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/build/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 120)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "Atail Btail 73\nlong-prefix-Atail Btail\n1\n2\n1\n" OR NOT err STREQUAL "")
  message(FATAL_ERROR "specialized extern output ${rc} [${out}] [${err}]")
endif()

# A real argument cannot share the canonical string or integer key.
file(WRITE "${root}/bad.sv" "class C #(type T=int); static T x; endclass\nmodule t; initial C#(real)::x=4; endmodule\n")
execute_process(COMMAND "${CC_MODEL}" --cc --top t --Mdir "${root}/bad" "${root}/bad.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 300)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VFE_STATIC_TYPE .*bad.sv:1 unsupported class type argument"
   OR EXISTS "${root}/bad/Vt.h")
  message(FATAL_ERROR "unsupported specialization ${rc} ${err}")
endif()
