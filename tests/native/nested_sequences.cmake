# Verify nested values through real generated storage and the public binary.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/rows.sv" [=[
module t;
  int rows[][$] = '{'{}, '{4}, '{5,6}};
  logic [3:0] fixed_rows[$][2] = '{'{19,2},'{1,14}};
  int cube[$][][$] = '{'{'{7},'{}},'{}};
  int empty[][] = '{};
  int flat[] = '{1,2,3};
  int q[$] = '{};
  initial begin
    $display("%p", rows);
    $display("%p", fixed_rows);
    $display("%p", cube);
    $display("%p", empty);
    $display("%0d %0d", rows.size(), $unpacked_dimensions(cube));
    $display("%0d %0d %0d %p", $size(flat), $size(rows), $size(q), q);
    if ($high(q) != -1) $stop;
    q.push_back(12);
    if ($right(q) != 0 || $size(q) != 1) $stop;
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --top t --prefix Vprobe -O3
  --Mdir "${root}/model" "${root}/rows.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "nested build failed: ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vprobe${EXT}" RESULT_VARIABLE rc
  OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 120)
set(expected "'{'{}, '{'h4}, '{'h5, 'h6}}\n'{'{'h3, 'h2}, '{'h1, 'he}}\n'{'{'{'h7}, '{}}, '{}}\n'{}\n3 3\n3 3 0 '{}\n")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
  message(FATAL_ERROR "nested output: ${rc} [${out}] [${err}]")
endif()

# A missing fixed element cannot be filled with an implicit zero.
file(WRITE "${root}/short.sv" "module t; int a[][2] = '{'{1}}; endmodule\n")
execute_process(COMMAND "${CC_MODEL}" --cc --top t --Mdir "${root}/bad" "${root}/short.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 300)
if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*short.sv:1:.*nested fixed row length mismatch")
  message(FATAL_ERROR "missing invalid-shape diagnostic: ${rc} ${err}")
endif()
