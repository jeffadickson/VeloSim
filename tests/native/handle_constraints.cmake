# QUAL-155. Exercise the actual generated models in separate directories.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
function(check_model name source marker)
  execute_process(COMMAND "${CC_MODEL}" --binary --top t --verilator-compat --Mdir "${root}/${name}"
    ${ARGN} "${CMAKE_CURRENT_LIST_DIR}/${source}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
  if(NOT rc STREQUAL "0")
    message(FATAL_ERROR "${name} build failed [${rc}] ${err}")
  endif()
  execute_process(COMMAND "${root}/${name}/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 120)
  string(REPLACE "\r" "" out "${out}")
  # Each selected-child trial must report success and an unchanged frozen
  # sibling. The SV fixture checks the actual projection and identity.
  if(source STREQUAL "../../verification/m10/selected-handles")
    set(trace "ok=1 a.val=[0-9]+ a.tag=[1-7] b.val=4 b.tag=[1-7]\n")
    string(REGEX MATCHALL "${trace}" trials "${out}")
    list(LENGTH trials count)
    if(NOT count EQUAL 8)
      message(FATAL_ERROR "${name} incomplete trials [${rc}] ${out}")
    endif()
    string(REGEX REPLACE "${trace}" "" out "${out}")
  endif()
  if(NOT rc STREQUAL "0" OR NOT out STREQUAL "${marker}\n")
    message(FATAL_ERROR "${name} trace [${rc}] ${out}")
  endif()
endfunction()
check_model(dyn handle_foreach "container identity checked" +define+DIRECT +define+DRAW)
check_model(queue handle_foreach "container identity checked" +define+QUEUE +define+DIRECT +define+DRAW)
check_model(atomic_dyn handle_transaction "atomic draw checked" +define+STREAM_CHECK)
check_model(atomic_queue handle_transaction "atomic draw checked" +define+QUEUE +define+STREAM_CHECK)

foreach(probe IN ITEMS ALIAS_SLOT SIZED_RANGE)
  check_model(${probe} ../../verification/m10/selected-handles "selected child checked" +define+${probe})
endforeach()

# Reject unsupported graphs and mismatched projection paths before emission.
function(reject name extra predicate diagnostic)
  file(WRITE "${root}/${name}.sv" "class E; rand int x; ${extra} endclass
class B; rand E items[]; endclass
module t; B b; initial if (b.randomize() with {foreach(items[i]) { ${predicate}; }}) $stop; endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --cc --top t --verilator-compat --Mdir "${root}/${name}"
    "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "${diagnostic}" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missing rejection ${name} [${rc}] ${err}")
  endif()
endfunction()
reject(wrong_index "" "items[j].x>0" "VFE_UNSUPPORTED_INLINE_CONSTRAINT")
reject(wrong_base "" "other[i].x>0" "VFE_UNSUPPORTED_INLINE_CONSTRAINT")
reject(missing "" "items[i].missing>0" "VSIM_UNSUPPORTED")
reject(fixed "int state;" "items[i].state>0" "VSIM_UNSUPPORTED")
reject(nested "rand E child;" "items[i].x>0" "RAND_HANDLE_GRAPH")
reject(hook "function void pre_randomize(); endfunction" "items[i].x>0" "RAND_HANDLE_GRAPH")

check_model(receiver_bounds receiver_bounds "receiver bounds checked")

check_model(explicit_field explicit_field "explicit field checked")

# A mixed predicate must never be treated as a partial draw.
function(reject_field name fields predicate)
  file(WRITE "${root}/${name}.sv" "class E; ${fields} endclass
module t; E e; initial if (e.randomize(x) with { ${predicate}; }) $stop; endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --cc --top t --verilator-compat --Mdir "${root}/${name}"
    "${root}/${name}.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
  if(NOT rc STREQUAL "1" OR NOT err MATCHES "RAND_FIELD_LIST" OR EXISTS "${root}/${name}/Vt.h")
    message(FATAL_ERROR "missing field rejection ${name} [${rc}] ${err}")
  endif()
endfunction()
reject_field(foreign_field "int x,y;" "x>0 && y<3")
reject_field(const_field "const int x=1;" "x==1")
reject_field(static_field "static int x;" "x==1")
reject_field(declared_field "rand int x; constraint limit { x<5; }" "x==9")

# QUAL-161. Check exact warning order and source origin independently
# of the SV oracle for return values and failure atomicity.
set(capture_dir "${root}/capture")
execute_process(COMMAND "${CC_MODEL}" --binary --top t --verilator-compat --Mdir "${capture_dir}"
  "${CMAKE_CURRENT_LIST_DIR}/input_capture.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "capture build [${rc}] ${err}")
endif()
function(check_capture show)
  execute_process(COMMAND "${capture_dir}/Vt${EXT}" ${ARGN} RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 120)
  string(REPLACE "\r" "" out "${out}")
  string(REPLACE "\\" "/" out "${out}")
  set(expected "")
  if(show)
    file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/input_capture.sv" lines ENCODING UTF-8)
    foreach(line IN ITEMS 4 7 5 7 12 13)
      math(EXPR idx "${line} - 1")
      list(GET lines ${idx} source)
      string(STRIP "${source}" source)
      string(APPEND expected "%Warning-UNSATCONSTR: ${CMAKE_CURRENT_LIST_DIR}/input_capture.sv:${line}: Unsatisfied constraint: '${source}'\n")
    endforeach()
  endif()
  if(NOT rc STREQUAL "0" OR NOT out STREQUAL "${expected}capture checked\n")
    message(FATAL_ERROR "capture [${rc}] ${out} expected ${expected}")
  endif()
endfunction()
check_capture(TRUE)
check_capture(FALSE +verilator+wno+unsatconstr+1)
check_capture(TRUE +verilator+wno+unsatconstr+10)
check_capture(TRUE +verilator+wno+unsatconstr+1 +verilator+wno+unsatconstr+0)

# A receiver property shadows a bare input with the same spelling.
file(READ "${CMAKE_CURRENT_LIST_DIR}/input_capture.sv" source)
string(REPLACE "addr, data;" "addr, data; bit [7:0] a;" source "${source}")
file(WRITE "${root}/shadow.sv" "${source}")
execute_process(COMMAND "${CC_MODEL}" --cc --top t --verilator-compat --Mdir "${root}/shadow"
  "${root}/shadow.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "RAND_CAPTURE_SHADOW" OR EXISTS "${root}/shadow/Vt.h")
  message(FATAL_ERROR "missing receiver shadow rejection [${rc}] ${err}")
endif()

check_model(field_order field_order "order checked")
# Reject signedness mismatches instead of silently comparing raw bit patterns.
file(WRITE "${root}/mixed_order.sv" "class E; rand int x; rand bit [31:0] y; endclass
module t; E e; initial if (e.randomize() with {x<y;}) $stop; endmodule\n")
execute_process(COMMAND "${CC_MODEL}" --cc --top t --verilator-compat --Mdir "${root}/mixed_order"
  "${root}/mixed_order.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED" OR EXISTS "${root}/mixed_order/Vt.h")
  message(FATAL_ERROR "missing signedness rejection [${rc}] ${err}")
endif()

check_model(state_bounds state_bounds "state bounds checked")

check_model(inherited_modes inherited_modes "inherited modes checked")

# Both leaves of a derived parent are drawn together.
file(WRITE "${root}/derived_pair.sv" "class Leaf; rand int x; endclass
class Parent; rand Leaf first; function new(); first=new; endfunction endclass
class Child extends Parent; rand Leaf second; endclass
module t; Child c; int a, b, same; initial begin c=new; if (!c.randomize() || c.second!=null) $stop;
  c.second=new; repeat (8) begin if (!c.randomize()) $stop; a|=c.first.x; b|=c.second.x; same+=int'(c.first.x==c.second.x); end
  if (a==0 || b==0 || same>1) $stop; $display(\"derived pair checked\"); $finish; end endmodule\n")
execute_process(COMMAND "${CC_MODEL}" --binary --top t --verilator-compat --Mdir "${root}/derived_pair"
  "${root}/derived_pair.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "derived pair build [${rc}] ${err}")
endif()
execute_process(COMMAND "${root}/derived_pair/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 120)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "derived pair checked\n")
  message(FATAL_ERROR "derived pair trace [${rc}] ${out}")
endif()

check_model(automatic_entry automatic_entry "block entry checked")
check_model(field_list field_list "field list checked")
