# VSIM-M10-QUAL-027. Use a fresh directory and compare the complete
# transcript so a fabricated scalar zero cannot pass as an empty map.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
execute_process(COMMAND "${CC_MODEL}" --binary --top t --Mdir "${root}/model"
  "${CMAKE_CURRENT_LIST_DIR}/assoc_pattern.sv" RESULT_VARIABLE rc TIMEOUT 90)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "Pattern model build failed with ${rc}")
endif()
set(expected [=[
'{}
'{'h2:"ok", 'hf:"hi"}
'{"one":"alpha", "two":"beta"}
'{"max":'hff, "zero":'h0}
'{'h0:'h0, 'ha:'h1f}
"alpha"|alpha
'{'h2:"ok", 'hf:"hi"}
"alpha"
]=])
execute_process(COMMAND "${root}/model/Vt${EXT}" TIMEOUT 5
  RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
  message(FATAL_ERROR "Pattern result ${rc} [${out}] [${err}]")
endif()

# A class handle cannot be converted to an integer or string key by
# this formatter. Reject at generation instead of emitting invalid C++.
file(WRITE "${root}/handles.sv" [=[
class Key; int tag; endclass
module t;
  int values[Key];
  initial $display("%p", values);
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --cc --verilator-compat --top t
  --Mdir "${root}/reject" "${root}/handles.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*handles.sv:4:[0-9]+ associative pattern with class handles")
  message(FATAL_ERROR "Expected located rejection, received ${rc} [${err}]")
endif()

# VSIM-M10-QUAL-028. A missing read must leave the explicit key set intact.
execute_process(COMMAND "${CC_MODEL}" --binary --top t --Mdir "${root}/defaults"
  "${CMAKE_CURRENT_LIST_DIR}/assoc_default.sv" RESULT_VARIABLE rc TIMEOUT 90)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "Associative default model build failed with ${rc}")
endif()
set(expected [=[
1 value other
1 0
0 other
0 only other
only new
0 []
42 17 1
]=])
execute_process(COMMAND "${root}/defaults/Vt${EXT}" TIMEOUT 5
  RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
  message(FATAL_ERROR "Default lookup result ${rc} [${out}] [${err}]")
endif()
