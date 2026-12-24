# The library includes a decoy root. Only the explicit deck may supply a top.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}/deck/first" "${root}/deck/second")
file(WRITE "${root}/deck/top.sv" [=[
module t;
  wire [7:0] val;
  wrapper u(val);
  initial begin
    #1;
    $display("deck %0d", val);
    if (val != 42) $fatal;
    $finish;
  end
endmodule
]=])
file(WRITE "${root}/deck/lib.v" [=[
module decoy; initial $fatal; endmodule
module wrapper(output wire [7:0] value); mid m(value); endmodule
]=])
file(WRITE "${root}/deck/first/mid.vi" "module mid(output wire [7:0] v); leaf l(v); endmodule\n")
file(WRITE "${root}/deck/first/leaf.v" "module leaf(output wire [7:0] v); assign v = `VALUE; endmodule\n")
file(WRITE "${root}/deck/second/mid.vi" "module mid(output wire [7:0] v); assign v = 7; endmodule\n")
file(WRITE "${root}/deck/first/unused.v" "malformed HDL must never be parsed\n")
file(WRITE "${root}/deck/files.f" "+librescan +notimingchecks +libext+.v +libext+.vi +define+VALUE=42\n-y first -y second -v lib.v top.sv\n")
execute_process(COMMAND "${CC_MODEL}" --binary --timing --Mdir "${root}/model" -F "${root}/deck/files.f"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "deck build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 30)
string(STRIP "${out}" out)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "deck 42")
  message(FATAL_ERROR "deck trace ${rc} [${out}]")
endif()
function(reject name reason)
  execute_process(COMMAND "${CC_MODEL}" --cc --Mdir "${root}/${name}" ${ARGN} "${root}/deck/top.sv"
    RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
  if(NOT rc MATCHES "^[12]$" OR NOT err MATCHES "${reason}" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missed ${name} ${rc} ${err}")
  endif()
endfunction()
reject(missing "unknown module 'wrapper'" -y "${root}/deck/first")
reject(no_file "cannot read library" -v "${root}/missing.v")
reject(extension "invalid library extension" +libext+.vi++bad)
reject(partial "unknown module 'mid'" -v "${root}/deck/lib.v")
file(WRITE "${root}/deck/first/wrapper.v" "module wrong; endmodule\n")
reject(mismatch "does not define wrapper" -y "${root}/deck/first")
file(WRITE "${root}/deck/first/wrapper.v" "module wrapper; endmodule module t; endmodule\n")
reject(collision "duplicate library definition t" -y "${root}/deck/first")
