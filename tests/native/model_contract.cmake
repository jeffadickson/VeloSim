# Exercise a generated model through its public ports in the declared mode.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
execute_process(COMMAND "${CC_MODEL}" --cc ${MODE_FLAGS} --exe --build -O3 --top t --Mdir "${root}"
  "${CMAKE_CURRENT_LIST_DIR}/${CASE}.sv" "${CMAKE_CURRENT_LIST_DIR}/${CASE}.cpp"
  RESULT_VARIABLE result TIMEOUT 1200)
if(NOT result STREQUAL "0")
  message(FATAL_ERROR "${CASE} build failed: ${result}")
endif()
execute_process(COMMAND "${root}/Vt${EXT}" RESULT_VARIABLE result TIMEOUT 120)
if(NOT result STREQUAL "0")
  message(FATAL_ERROR "${CASE} host failed: ${result}")
endif()
