# Exercise both shared storage through two module boundaries and an
# ascending packed input projection with a nonzero right bound.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
execute_process(COMMAND "${CC_MODEL}" --binary --top t --timing --Mdir "${root}/model"
  "${CMAKE_CURRENT_LIST_DIR}/modport_alias.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 120)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "modport build ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vt${EXT}" RESULT_VARIABLE rc OUTPUT_VARIABLE out TIMEOUT 10)
string(STRIP "${out}" out)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "alias 37 ed")
  message(FATAL_ERROR "alias trace ${rc} [${out}]")
endif()
