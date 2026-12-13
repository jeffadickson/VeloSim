# A null handle is legal as a value and for static access. Instance use
# must halt with a source location, never crash or print the sentinel.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
function(probe id stmt failed)
  file(WRITE "${root}/${id}.sv" "class C;
  int x;
  static int count;
  function int value(); return x; endfunction
endclass
module t;
  C c;
  initial begin
    ${stmt}
    $display(\"sentinel\");
    $finish;
  end
endmodule\n")
  execute_process(COMMAND "${CC_MODEL}" --binary --top t --prefix Vprobe -O3
    --Mdir "${root}/${id}" "${root}/${id}.sv"
    RESULT_VARIABLE result ERROR_VARIABLE err TIMEOUT 120)
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "${id} build: ${result} ${err}")
  endif()
  execute_process(COMMAND "${root}/${id}/Vprobe${EXT}" TIMEOUT 5
    RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(failed)
    if(NOT status STREQUAL "1" OR NOT out STREQUAL "" OR
       NOT err MATCHES "%Error: .*[/\\\\]${id}.sv:9: Null pointer dereferenced\nAborting...\n$")
      message(FATAL_ERROR "${id} null diagnostic: ${status} [${out}] [${err}]")
    endif()
  elseif(NOT status STREQUAL "0" OR NOT out STREQUAL "sentinel\n" OR NOT err STREQUAL "")
    message(FATAL_ERROR "${id} valid reference: ${status} [${out}] [${err}]")
  endif()
endfunction()
probe(write "c.x = 4;" TRUE)
probe(copy "c = new c;" TRUE)
probe(clone "C d; c = new; c.x = 7; d = new c; c.x = 8; if (d.x != 7 || c == d) $stop;" FALSE)
probe(method "if (c.value()) $stop;" TRUE)
probe(valid "if (c != null) $stop; c.count = 3; c = new; c.x = 5; if (c.value() != 5 || c.count != 3) $stop;" FALSE)
