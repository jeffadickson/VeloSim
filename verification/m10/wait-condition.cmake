# Standalone semantic reproducer. Use a fresh output root for every run.
# A compiler rejection is safe but cannot establish semantic support.
if(NOT EXISTS "${CC_MODEL}" OR NOT DEFINED OUT OR OUT STREQUAL "" OR EXISTS "${OUT}")
  message(FATAL_ERROR "Set CC_MODEL to the compiler and OUT to a fresh directory")
endif()
file(MAKE_DIRECTORY "${OUT}")
execute_process(COMMAND "${CC_MODEL}" --binary --timing --top t --Mdir "${OUT}/model"
  "${CMAKE_CURRENT_LIST_DIR}/wait-condition.sv" RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "wait build ${rc} ${err}")
endif()
# Antivirus software can hold up the first launch of a new program for 10 seconds.
execute_process(COMMAND "${OUT}/model/Vt${CMAKE_EXECUTABLE_SUFFIX}" RESULT_VARIABLE rc
  OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 60)
string(REPLACE "\r" "" out "${out}")
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "RESUMED 5\n")
  message(FATAL_ERROR "wait expected RESUMED 5, got [${out}] exit ${rc} ${err}")
endif()
