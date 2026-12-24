# Package qualification inside the package must use declarations already
# elaborated there, including transitive aliases. A $unit homonym is unrelated.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
set(src "typedef bit [2:0] word_t;\npackage P;\n")
set(vars "")
set(stmts "")
foreach(w RANGE 1 64)
  math(EXPR high "${w}-1")
  string(APPEND src "typedef bit [${high}:0] word${w}; typedef P::word${w} copy${w}; typedef P::copy${w} alias${w};\n")
  string(APPEND vars "P::alias${w} x${w};\n")
  string(APPEND stmts "x${w}='1; if ($bits(x${w}) != ${w} || $countones(x${w}) != ${w}) $stop;\n")
endforeach()
string(APPEND src [=[
  typedef bit [11:0] word_t;
  typedef P::word_t word_alias_t;
  class C;
    int value;
    function new(int n); value=n; endfunction
  endclass
  typedef P::C handle_t;
endpackage
module t;
  P::handle_t h;
  P::C other;
  P::word_alias_t payload;
]=])
string(APPEND src "${vars}initial begin\n${stmts}")
string(APPEND src [=[
    h = new(31);
    other = h;
    other.value = 37;
    payload = '1;
    $display("%0d %0h %0d", $bits(payload), payload, h.value);
  end
endmodule
]=])
file(WRITE "${root}/probe.sv" "${src}")
execute_process(COMMAND "${CC_MODEL}" --binary --top t --Mdir "${root}/model"
  "${root}/probe.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "package build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vt${EXT}" RESULT_VARIABLE rc
  OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "12 fff 37\n" OR NOT err STREQUAL "")
  message(FATAL_ERROR "package alias ${rc} [${out}] [${err}]")
endif()
