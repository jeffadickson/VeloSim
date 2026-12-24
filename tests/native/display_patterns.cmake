# Compare all characters, including field padding. Never accept a partial print.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
execute_process(COMMAND "${CC_MODEL}" --binary --verilator-compat --top t
  --timescale 1ns/1ns --Mdir "${root}" "${CMAKE_CURRENT_LIST_DIR}/display_patterns.sv"
  RESULT_VARIABLE rc TIMEOUT 1200)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "display build ${rc}")
endif()
execute_process(COMMAND "${root}/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out
  ERROR_VARIABLE err TIMEOUT 120)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "-003 00000123\nextra  4\nstate Busy/Busy/13\nreal elements -2 1.25 0\nsigned -3 compact 'h1fd real 0.125\ntime 17.00ns\n")
  message(FATAL_ERROR "display result ${rc} [${out}] [${err}]")
endif()
