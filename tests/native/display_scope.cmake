# Scope is lexical even when sibling instances reuse the same class name.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/scope.sv" [=[
class C;
  class Nested;
    static function string path(); return $sformatf("nested %m"); endfunction
  endclass
  static function string path(); return $sformatf("unit %m"); endfunction
endclass
package P;
  class C;
    static function string path(); return $sformatf("package %m"); endfunction
  endclass
endpackage
module leaf;
  class C;
    static function string path(); return $sformatf("local %m"); endfunction
  endclass
  function string at_leaf(); return C::path(); endfunction
endmodule
module t;
  P::C pkg;
  leaf a();
  leaf b();
  initial begin
    pkg = new;
    $display("%m %%m");
    $display("%s", C::path());
    $display("%s", P::C::path());
    $display("%s", C::Nested::path());
    $display("%s", a.at_leaf());
    $display("%s", b.at_leaf());
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --prefix Vprobe --top t -O3
  --Mdir "${root}/gen" "${root}/scope.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "scope build failed: ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/gen/Vprobe${EXT}" RESULT_VARIABLE rc
  OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
# --binary leaves the model unnamed, as Verilator's generated main does.
# Scopes therefore start at the top module, without a "top." prefix.
set(expected "t %m\nunit $unit.C.path\npackage P.C.path\nnested $unit.C.Nested.path\nlocal t.a.C.path\nlocal t.b.C.path\n")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
  message(FATAL_ERROR "scope mismatch: ${rc} [${out}] [${err}]")
endif()
