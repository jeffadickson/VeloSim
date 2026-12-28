# VSIM-M10-QUAL-027. Use a fresh directory and compare the complete
# transcript so a fabricated scalar zero cannot pass as an empty map.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --top t --Mdir "${root}/model"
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
execute_process(COMMAND "${root}/model/Vt${EXT}" TIMEOUT 30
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
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --top t
  --Mdir "${root}/reject" "${root}/handles.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*handles.sv:4:[0-9]+ associative pattern with class handles")
  message(FATAL_ERROR "Expected located rejection, received ${rc} [${err}]")
endif()

# VSIM-M10-QUAL-028. A missing read must leave the explicit key set intact.
execute_process(COMMAND "${CC_MODEL}" --calendar --binary --top t --Mdir "${root}/defaults"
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
execute_process(COMMAND "${root}/defaults/Vt${EXT}" TIMEOUT 30
  RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
  message(FATAL_ERROR "Default lookup result ${rc} [${out}] [${err}]")
endif()

# VSIM-M10-QUAL-029. Check every line and require normal termination.
function(check_index_model name expected)
  execute_process(COMMAND "${CC_MODEL}" --calendar --binary --top t --Mdir "${root}/${name}" ${ARGN}
    "${CMAKE_CURRENT_LIST_DIR}/${name}.sv" RESULT_VARIABLE rc TIMEOUT 90)
  if(NOT rc STREQUAL "0")
    message(FATAL_ERROR "${name} model build failed with ${rc}")
  endif()
  execute_process(COMMAND "${root}/${name}/Vt${EXT}" TIMEOUT 30
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
    message(FATAL_ERROR "${name} result ${rc} [${out}] [${err}]")
  endif()
endfunction()
check_index_model(assoc_foreach [=[
empty=0
a 2
c 4
first=a
outer=42
]=])
check_index_model(assoc_wide [=[
2 10 20
'{'h1:'ha, 'h10000000000000001:'h14}
10 20
1 1
1 10000000000000001
'{'h10000000000000001:'h2, 'h1:'h1}
1 0 1
]=])

check_index_model(assoc_sweep [=[
size=512
left=256 bad=0
]=])

# Reject unsupported cursor narrowing before emitting invalid C++.
file(WRITE "${root}/bad_cursor.sv" [=[
module t;
  int m[bit [64:0]];
  int key, status;
  initial status=m.first(key);
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --top t
  --Mdir "${root}/cursor" "${root}/bad_cursor.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*bad_cursor.sv:4:[0-9]+ associative first requires one writable matching key variable")
  message(FATAL_ERROR "Expected located cursor rejection, received ${rc} [${err}]")
endif()

# VSIM-M10-QUAL-030. A wide spelling can still denote a small key.
check_index_model(assoc_wildcard [=[
first second 2
0 1
]=])
file(WRITE "${root}/high.sv" [=[
module t;
  int m[*];
  initial m[79'h10000000000000001]=7;
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --top t
  --Mdir "${root}/high" "${root}/high.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*high.sv:3:[0-9]+ wide associative index requires a declared packed key type")
  message(FATAL_ERROR "Expected located wildcard rejection, received ${rc} [${err}]")
endif()

# VSIM-M10-QUAL-031. Static declarations must not reapply on loop entry.
check_index_model(assoc_init [=[
letters empty 1
new empty 1
first missing 1
123 45 1
]=])

# VSIM-M10-QUAL-033. Reentry, continue, break and a static control.
check_index_model(assoc_auto [=[
0 0 17 0
0 1 17 1
0 2 17 2
]=])

# A delayed or deferred write cannot outlive a stack-local map.
function(reject_map_escape name stmt reason)
  file(WRITE "${root}/${name}.sv"
    "module t;\n  initial begin\n    automatic int d[int];\n    ${stmt}\n  end\nendmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --top t
    --Mdir "${root}/${name}" "${root}/${name}.sv"
    RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*${name}.sv:4:[0-9]+ ${reason}")
    message(FATAL_ERROR "Expected ${name} lifetime rejection, received ${rc} [${err}]")
  endif()
endfunction()
reject_map_escape(delay "#1 d[1]=2;" "delay across automatic map lifetime")
reject_map_escape(nba "d[1] <= 3;" "nonblocking assignment to automatic map")

# VSIM-M10-QUAL-032. The iterator and its position must remain distinct.
check_index_model(array_index [=[
3 19
20
11 65
]=])
file(WRITE "${root}/negative.sv" [=[
module t;
  int m[string];
  int s;
  initial s=m.sum() with (item.index);
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --top t
  --Mdir "${root}/negative" "${root}/negative.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*negative.sv:4:[0-9]+ unsupported index domain for array method with clause")
  message(FATAL_ERROR "Expected iterator domain rejection, received ${rc} [${err}]")
endif()

check_index_model(wildcard_pattern [=[
'{"a":'h1, "b":'h2} '{'h61:'h1}
'{"a":'h3, "b":'h2} 3 2
'{"b":'h2} 0
]=])

check_index_model(function_queue [=[
11
21
31
]=])

check_index_model(function_map [=[
1 hit missing
1 missing hit
1 hit missing
1 hit missing
]=])

# Incompatible key domains must fail before native compilation.
file(WRITE "${root}/map_mismatch.sv" [=[
module t;
  typedef int dict_t[int];
  function automatic dict_t make();
    dict_t tmp;
    return tmp;
  endfunction
  int wrong[string];
  initial wrong=make();
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --top t
  --Mdir "${root}/map_mismatch" "${root}/map_mismatch.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*map_mismatch.sv:8:[0-9]+ incompatible associative function result")
  message(FATAL_ERROR "Expected incompatible result diagnostic, received ${rc} [${err}]")
endif()

check_index_model(function_effects [=[
1
-1
effect
7
]=])

check_index_model(sequence_concat [=[
5 two one three one one
8 2 3 1 2 3 4 2 3
]=])

file(WRITE "${root}/concat_domain.sv" [=[
module t;
  int q[$];
  string a[];
  initial a = {q, "s"};
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --top t
  --Mdir "${root}/concat_domain" "${root}/concat_domain.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*concat_domain.sv:4:[0-9]+ unsupported unpacked concatenation domain")
  message(FATAL_ERROR "Expected concatenation domain rejection, received ${rc} [${err}]")
endif()

check_index_model(function_counter [=[
5
6
7
]=])

check_index_model(function_row [=[
7 11 0 0
7 0 12 0
7 0 0 13
]=])

file(WRITE "${root}/row_domain.sv" [=[
module t;
  typedef int row_t[8];
  function automatic row_t make();
    row_t tmp;
    return tmp;
  endfunction
  int wrong[4];
  initial wrong = make();
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --top t
  --Mdir "${root}/row_domain" "${root}/row_domain.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*row_domain.sv:8:[0-9]+ incompatible fixed array result")
  message(FATAL_ERROR "Expected fixed domain mismatch, received ${rc} [${err}]")
endif()

check_index_model(indexed_pattern [=[
10203
20 30
30 20
1 2 3
]=])

file(WRITE "${root}/duplicate_index.sv" [=[
module t;
  int d[1:2];
  initial d = '{1:5,1:6};
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --top t
  --Mdir "${root}/duplicate_index" "${root}/duplicate_index.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VFE_PATTERN_INDEX .*duplicate_index.sv:3 duplicate index")
  message(FATAL_ERROR "Expected duplicate pattern index rejection, received ${rc} [${err}]")
endif()

# VSIM-M10-QUAL-042. The same invalid coordinate reads zero or X
# according to the selected mode. Both modes must ignore the write.
check_index_model(checked_index "0 0\n55 66\n55 0\n77 0\n")
set(root "${root}/four")
file(MAKE_DIRECTORY "${root}")
check_index_model(checked_index "xx xx\n55 66\n55 xx\n77 xx\n" --4state)

# VSIM-M10-QUAL-096. A handle in braces must retain object identity.
check_index_model(singleton_sequence [=[
single 37 13 13
checked 128
]=] --verilator-compat)

file(WRITE "${root}/singleton_bad.sv" [=[
module t;
  int q[$];
  string d[];
  initial d = {q};
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --calendar --cc --verilator-compat --top t
  --Mdir "${root}/singleton_bad" "${root}/singleton_bad.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*singleton_bad.sv:4:[0-9]+ unsupported unpacked concatenation domain"
    OR EXISTS "${root}/singleton_bad/Vt.h")
  message(FATAL_ERROR "Expected singleton domain rejection, received ${rc} [${err}]")
endif()

# VSIM-M10-QUAL-097. A scalar fallback compares two fabricated zeros.
check_index_model(sequence_equal "compared 64\n" --verilator-compat)
check_index_model(sequence_declaration "init 45 two 2\n" --verilator-compat)

function(reject_sequence_comparison name body mode)
  file(WRITE "${root}/${name}.sv" "module t; ${body} endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --calendar --cc "${mode}" --top t
    --Mdir "${root}/${name}" "${root}/${name}.sv"
    RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 15)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*${name}.sv:1:[0-9]+ unsupported or incompatible sequence comparison"
      OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "Expected ${name} rejection, received ${rc} [${err}]")
  endif()
endfunction()
reject_sequence_comparison(mismatch "int a[$]; string b[]; initial if(a == b) $stop;" --verilator-compat)
reject_sequence_comparison(scalar "int a[$]; initial if(a != 0) $stop;" --verilator-compat)
reject_sequence_comparison(order "int a[$], b[$]; initial if(a < b) $stop;" --verilator-compat)
reject_sequence_comparison(four "int a[$], b[$]; initial if(a == b) $stop;" --4state)
reject_sequence_comparison(nested "int a[$][$], b[$][$]; initial if(a === b) $stop;" --verilator-compat)
