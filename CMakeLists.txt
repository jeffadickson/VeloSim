cmake_minimum_required(VERSION 3.25)
project(VeloSim LANGUAGES C CXX)
include(CheckCXXCompilerFlag)
if("cxx_std_26" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
  set(CMAKE_CXX_STANDARD 26)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
else()
  if(MSVC)
    check_cxx_compiler_flag("/std:c++latest" VELOSIM_HAS_CXX26_FLAG)
  else()
    check_cxx_compiler_flag("-std=c++26" VELOSIM_HAS_CXX26_FLAG)
  endif()
  if(VELOSIM_HAS_CXX26_FLAG)
    set(CMAKE_CXX_STANDARD 26)
    set(CMAKE_CXX_STANDARD_REQUIRED OFF)
    if(NOT CMAKE_CXX26_STANDARD_COMPILE_OPTION)
      if(MSVC)
        add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/std:c++latest>)
      else()
        add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-std=c++26>)
      endif()
    endif()
  elseif("cxx_std_23" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
    set(CMAKE_CXX_STANDARD 23)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
  else()
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
  endif()
endif()
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
option(VELOSIM_BUILD_UHDM "Build tools against an installed matching UHDM" OFF)
option(VELOSIM_SLANG_FRONTEND "Build in-process MikePopoloski/slang C++26 RTL lowerer" OFF)
option(VELOSIM_BUILD_GPU "Build vendor-neutral WebGPU/WGSL batch RTL simulation subproject" OFF)
option(VELOSIM_BUILD_COMPILER "Build velosim_cc direct C++26 RTL compiler (requires vfe_cpp)" OFF)
set(VELOSIM_VFE_CPP_DIR "" CACHE PATH "Path to velosim-frontend/cpp (defaults to ../veloformal/velosim-frontend/cpp)")
option(VELOSIM_COVERAGE "Instrument VeloSim C++ with LLVM source coverage" OFF)
option(VELOSIM_SANITIZERS "Enable address and undefined behavior sanitizers" OFF)
find_package(Threads REQUIRED)
add_library(velosim_options INTERFACE)
if(WIN32 AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  execute_process(COMMAND "${CMAKE_CXX_COMPILER}" --print-resource-dir OUTPUT_VARIABLE _clang_res OUTPUT_STRIP_TRAILING_WHITESPACE)
  if(CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "ARM64")
    set(_clang_arch aarch64)
  else()
    set(_clang_arch x86_64)
  endif()
  find_library(_clang_builtins NAMES clang_rt.builtins-${_clang_arch} PATHS "${_clang_res}/lib/windows" NO_DEFAULT_PATH)
  if(_clang_builtins)
    target_link_libraries(velosim_options INTERFACE "${_clang_builtins}")
  endif()
endif()
if(VELOSIM_COVERAGE)
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang" OR NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "LLVM coverage requires Clang")
  endif()
  target_compile_options(velosim_options INTERFACE -fprofile-instr-generate -fcoverage-mapping)
  target_link_options(velosim_options INTERFACE -fprofile-instr-generate)
endif()
if(VELOSIM_SANITIZERS)
  if(MSVC)
    message(FATAL_ERROR "Sanitizer configuration currently requires GCC or Clang")
  endif()
  target_compile_options(velosim_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(velosim_options INTERFACE -fsanitize=address,undefined)
endif()
add_library(velosim_ir SHARED native/ir/engine.cpp)
add_library(velosim_scheduler SHARED native/scheduler.cpp)
add_library(velosim_vpi SHARED native/rtl/vpi.cpp)
target_compile_definitions(velosim_vpi PRIVATE VELOSIM_VPI_BUILD)
target_include_directories(velosim_vpi PUBLIC native/rtl)
target_link_libraries(velosim_vpi PRIVATE velosim_options ${CMAKE_DL_LIBS})
foreach(target velosim_ir velosim_scheduler)
  set_target_properties(${target} PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES)
  target_include_directories(${target} PUBLIC native/include)
  target_link_libraries(${target} PRIVATE Threads::Threads velosim_options)
endforeach()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_link_options(velosim_ir PRIVATE "LINKER:--version-script=${CMAKE_CURRENT_SOURCE_DIR}/native/ir/exports.map")
  target_link_options(velosim_scheduler PRIVATE "LINKER:--version-script=${CMAKE_CURRENT_SOURCE_DIR}/native/scheduler.exports.map")
  set_property(TARGET velosim_ir APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/native/ir/exports.map")
  set_property(TARGET velosim_scheduler APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/native/scheduler.exports.map")
endif()
include(CTest)
include(cmake/Mull.cmake)
include(cmake/SVIntQualification.cmake)
add_library(velosim_dram SHARED native/cosim/models/static_dram_plugin.cpp)
add_library(velosim_uart SHARED native/cosim/models/static_uart_plugin.cpp)
add_library(velosim_spi_flash SHARED native/cosim/models/static_spi_flash_plugin.cpp)
add_library(velosim_axi4lite SHARED native/cosim/models/static_axi4lite_slave_plugin.cpp)
foreach(cosim_mod velosim_dram velosim_uart velosim_spi_flash velosim_axi4lite)
  target_include_directories(${cosim_mod} PUBLIC native/cosim)
  target_link_libraries(${cosim_mod} PRIVATE velosim_options)
endforeach()
add_executable(velosim_cosim_worker native/cosim/velosim_cosim_worker.cpp)
target_include_directories(velosim_cosim_worker PRIVATE native/cosim)
target_link_libraries(velosim_cosim_worker PRIVATE velosim_options ${CMAKE_DL_LIBS} Threads::Threads)
add_library(velosim_cosim_isolated SHARED native/cosim/velosim_cosim_isolated_plugin.cpp)
target_include_directories(velosim_cosim_isolated PUBLIC native/cosim)
target_link_libraries(velosim_cosim_isolated PRIVATE velosim_options ${CMAKE_DL_LIBS} Threads::Threads)
if(BUILD_TESTING)
  add_library(velosim_external_plugin MODULE examples/external_plugin.c)
  target_compile_definitions(velosim_external_plugin PRIVATE VELOSIM_PLUGIN_TOP="test")
  target_link_libraries(velosim_external_plugin PRIVATE velosim_vpi velosim_options)
  add_executable(velosim_external_tests tests/native/external_tests.cpp)
  target_link_libraries(velosim_external_tests PRIVATE velosim_vpi velosim_options Threads::Threads)
  add_test(NAME external_interfaces COMMAND velosim_external_tests $<TARGET_FILE:velosim_external_plugin>)
  add_library(velosim_faulty_cosim MODULE tests/native/faulty_cosim_plugin.cpp)
  target_include_directories(velosim_faulty_cosim PRIVATE native/cosim)
  target_link_libraries(velosim_faulty_cosim PRIVATE velosim_options)
  add_executable(velosim_cosim_tests tests/native/cosim_tests.cpp)
  target_include_directories(velosim_cosim_tests PRIVATE native/cosim native/rtl)
  target_link_libraries(velosim_cosim_tests PRIVATE velosim_vpi velosim_options ${CMAKE_DL_LIBS} Threads::Threads)
  add_test(NAME cosim_devices COMMAND velosim_cosim_tests
    $<TARGET_FILE:velosim_dram>
    $<TARGET_FILE:velosim_faulty_cosim>
    $<TARGET_FILE:velosim_uart>
    $<TARGET_FILE:velosim_spi_flash>
    $<TARGET_FILE:velosim_axi4lite>
    $<TARGET_FILE:velosim_cosim_worker>
    $<TARGET_FILE:velosim_cosim_isolated>)
  add_executable(velosim_rtl_tests tests/native/rtl_runtime_tests.cpp)
  target_link_libraries(velosim_rtl_tests PRIVATE velosim_options)
  add_test(NAME rtl_runtime COMMAND velosim_rtl_tests)
  add_executable(velosim_queue_tests tests/native/rtl_queue_tests.cpp)
  target_link_libraries(velosim_queue_tests PRIVATE velosim_options)
  add_test(NAME rtl_queue COMMAND velosim_queue_tests)
  add_executable(velosim_associative_tests tests/native/rtl_associative_tests.cpp)
  target_link_libraries(velosim_associative_tests PRIVATE velosim_options)
  add_test(NAME rtl_associative COMMAND velosim_associative_tests)
  add_executable(velosim_container_event_tests tests/native/container_event_tests.cpp)
  target_link_libraries(velosim_container_event_tests PRIVATE velosim_options)
  add_test(NAME container_events COMMAND velosim_container_event_tests)
  add_executable(velosim_hdl_scheduler_tests tests/native/hdl_scheduler_tests.cpp)
  target_link_libraries(velosim_hdl_scheduler_tests PRIVATE velosim_options)
  velosim_mutation_target(velosim_hdl_scheduler_tests)
  add_test(NAME hdl_scheduler COMMAND velosim_hdl_scheduler_tests)
  add_executable(velosim_native_tests tests/native/abi_tests.cpp)
  target_link_libraries(velosim_native_tests PRIVATE velosim_ir velosim_scheduler velosim_options)
  add_test(NAME native_abi COMMAND velosim_native_tests)
  add_executable(velosim_c_abi_tests tests/native/c_abi_tests.c)
  set_target_properties(velosim_c_abi_tests PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED YES LINKER_LANGUAGE CXX)
  target_link_libraries(velosim_c_abi_tests PRIVATE velosim_ir velosim_scheduler velosim_options)
  add_test(NAME c_abi COMMAND velosim_c_abi_tests)
  add_executable(velosim_word_tests tests/native/word_tests.cpp)
  target_link_libraries(velosim_word_tests PRIVATE velosim_ir velosim_options)
  add_test(NAME word_abi COMMAND velosim_word_tests)
  add_executable(velosim_json_tests tests/test_json_escape.cpp)
  target_link_libraries(velosim_json_tests PRIVATE velosim_options)
  if(MSVC)
    target_compile_options(velosim_json_tests PRIVATE /UNDEBUG)
  else()
    target_compile_options(velosim_json_tests PRIVATE -UNDEBUG)
  endif()
  add_test(NAME json_escape COMMAND velosim_json_tests)
  add_executable(velosim_cpp26_simd_tests tests/native/cpp26_simd_tests.cpp)
  target_link_libraries(velosim_cpp26_simd_tests PRIVATE velosim_options Threads::Threads)
  add_test(NAME cpp26_simd COMMAND velosim_cpp26_simd_tests)
  add_executable(velosim_threads_tests tests/native/threads_tests.cpp)
  target_include_directories(velosim_threads_tests PRIVATE native/compiler)
  target_compile_features(velosim_threads_tests PRIVATE cxx_std_20)
  target_link_libraries(velosim_threads_tests PRIVATE velosim_options Threads::Threads)
  add_test(NAME threads COMMAND velosim_threads_tests)
endif()
if(VELOSIM_BUILD_UHDM)
  add_subdirectory(native/uhdm)
endif()
if(VELOSIM_SLANG_FRONTEND)
  add_subdirectory(native/slang)
endif()
if(VELOSIM_BUILD_COMPILER)
  if(NOT VELOSIM_VFE_CPP_DIR)
    set(VELOSIM_VFE_CPP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../veloformal/velosim-frontend/cpp")
  endif()
  if(NOT EXISTS "${VELOSIM_VFE_CPP_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "VELOSIM_BUILD_COMPILER=ON requires VELOSIM_VFE_CPP_DIR pointing at velosim-frontend/cpp (not found: ${VELOSIM_VFE_CPP_DIR})")
  endif()
  add_subdirectory("${VELOSIM_VFE_CPP_DIR}" "${CMAKE_BINARY_DIR}/vfe_cpp_build" EXCLUDE_FROM_ALL)
  add_library(velosim_compiler STATIC native/compiler/cpp_codegen.cpp native/compiler/coverage.cpp
    native/compiler/coverage_machines.cpp native/compiler/cpp_pieces.cpp native/compiler/model_build.cpp native/compiler/object_store.cpp
    native/compiler/generator_cache.cpp
    native/compiler/deep_stack.cpp)
  target_include_directories(velosim_compiler PUBLIC native/compiler)
  find_package(Threads REQUIRED)
  target_link_libraries(velosim_compiler PUBLIC vfe_cpp Threads::Threads)
  # Embed the Verilator-compatible runtime header into velosim_cc (regenerated when the header changes).
  set(VELOSIM_RUNTIME_HPP "${CMAKE_CURRENT_SOURCE_DIR}/native/compiler/velosim_verilated.hpp")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${VELOSIM_RUNTIME_HPP}")
  file(READ "${VELOSIM_RUNTIME_HPP}" _vs_rt_hex HEX)
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _vs_rt_arr "${_vs_rt_hex}")
  file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/generated")
  file(WRITE "${CMAKE_BINARY_DIR}/generated/velosim_verilated_data.inc.tmp" "${_vs_rt_arr}\n")
  execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "${CMAKE_BINARY_DIR}/generated/velosim_verilated_data.inc.tmp" "${CMAKE_BINARY_DIR}/generated/velosim_verilated_data.inc")
  # velosim_build and velosim_cc carry what connects a model to LogForge, and what it uses of RailwayForge.
  foreach(_vs_file IN ITEMS native/compiler/velosim_log.hpp native/compiler/velosim_messages.cpp external/LogForge/logforge.hpp
      native/compiler/velosim_files.hpp native/compiler/velosim_railway.hpp native/compiler/velosim_simd.hpp)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${_vs_file}")
    get_filename_component(_vs_name "${_vs_file}" NAME_WE)
    file(READ "${_vs_file}" _vs_hex HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _vs_arr "${_vs_hex}")
    file(WRITE "${CMAKE_BINARY_DIR}/generated/${_vs_name}_data.inc.tmp" "${_vs_arr}\n")
    execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_if_different
      "${CMAKE_BINARY_DIR}/generated/${_vs_name}_data.inc.tmp" "${CMAKE_BINARY_DIR}/generated/${_vs_name}_data.inc")
  endforeach()
  target_include_directories(velosim_compiler PRIVATE "${CMAKE_BINARY_DIR}/generated")
  # Programs that link this send their messages through LogForge. A static library would lose it, because nothing calls it.
  add_library(velosim_messages OBJECT native/compiler/velosim_messages.cpp)
  target_include_directories(velosim_messages PRIVATE native/compiler)
  target_include_directories(velosim_messages SYSTEM PRIVATE external/LogForge)
  set(VELOSIM_LV_HPP "${CMAKE_CURRENT_SOURCE_DIR}/native/compiler/velosim_lv.hpp")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${VELOSIM_LV_HPP}")
  file(READ "${VELOSIM_LV_HPP}" _vs_lv_hex HEX)
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _vs_lv_arr "${_vs_lv_hex}")
  file(WRITE "${CMAKE_BINARY_DIR}/generated/velosim_lv_data.inc.tmp" "${_vs_lv_arr}\n")
  execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "${CMAKE_BINARY_DIR}/generated/velosim_lv_data.inc.tmp" "${CMAKE_BINARY_DIR}/generated/velosim_lv_data.inc")
  set(VELOSIM_DECLS_H "${CMAKE_CURRENT_SOURCE_DIR}/native/compiler/velosim_vpi_decls.h")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${VELOSIM_DECLS_H}")
  file(READ "${VELOSIM_DECLS_H}" _vs_decl_hex HEX)
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _vs_decl_arr "${_vs_decl_hex}")
  file(WRITE "${CMAKE_BINARY_DIR}/generated/velosim_vpi_decls_data.inc.tmp" "${_vs_decl_arr}\n")
  execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "${CMAKE_BINARY_DIR}/generated/velosim_vpi_decls_data.inc.tmp" "${CMAKE_BINARY_DIR}/generated/velosim_vpi_decls_data.inc")
  set(VELOSIM_SVDPI_H "${CMAKE_CURRENT_SOURCE_DIR}/native/compiler/svdpi.h")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${VELOSIM_SVDPI_H}")
  file(READ "${VELOSIM_SVDPI_H}" _vs_svdpi_hex HEX)
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _vs_svdpi_arr "${_vs_svdpi_hex}")
  file(WRITE "${CMAKE_BINARY_DIR}/generated/svdpi_data.inc.tmp" "${_vs_svdpi_arr}\n")
  execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "${CMAKE_BINARY_DIR}/generated/svdpi_data.inc.tmp" "${CMAKE_BINARY_DIR}/generated/svdpi_data.inc")
  set(VELOSIM_SOLVER_HPP "${CMAKE_CURRENT_SOURCE_DIR}/native/compiler/velosim_solver.hpp")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${VELOSIM_SOLVER_HPP}")
  file(READ "${VELOSIM_SOLVER_HPP}" _vs_solver_hex HEX)
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _vs_solver_arr "${_vs_solver_hex}")
  file(WRITE "${CMAKE_BINARY_DIR}/generated/velosim_solver_data.inc.tmp" "${_vs_solver_arr}\n")
  execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "${CMAKE_BINARY_DIR}/generated/velosim_solver_data.inc.tmp" "${CMAKE_BINARY_DIR}/generated/velosim_solver_data.inc")
  set(VELOSIM_VPI_OBJECTS_HPP "${CMAKE_CURRENT_SOURCE_DIR}/native/compiler/velosim_vpi_objects.hpp")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${VELOSIM_VPI_OBJECTS_HPP}")
  file(READ "${VELOSIM_VPI_OBJECTS_HPP}" _vs_vpiobj_hex HEX)
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _vs_vpiobj_arr "${_vs_vpiobj_hex}")
  file(WRITE "${CMAKE_BINARY_DIR}/generated/velosim_vpi_objects_data.inc.tmp" "${_vs_vpiobj_arr}\n")
  execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "${CMAKE_BINARY_DIR}/generated/velosim_vpi_objects_data.inc.tmp" "${CMAKE_BINARY_DIR}/generated/velosim_vpi_objects_data.inc")
  set(VELOSIM_STB_CPP "${CMAKE_CURRENT_SOURCE_DIR}/native/compiler/velosim_stb_main.cpp")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${VELOSIM_STB_CPP}")
  file(READ "${VELOSIM_STB_CPP}" _vs_stb_hex HEX)
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _vs_stb_arr "${_vs_stb_hex}")
  file(WRITE "${CMAKE_BINARY_DIR}/generated/velosim_stb_main_data.inc.tmp" "${_vs_stb_arr}\n")
  execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "${CMAKE_BINARY_DIR}/generated/velosim_stb_main_data.inc.tmp" "${CMAKE_BINARY_DIR}/generated/velosim_stb_main_data.inc")
  set_property(SOURCE native/compiler/cpp_codegen.cpp APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/native/compiler/cpp_codegen_4state.inc"
    "${CMAKE_CURRENT_SOURCE_DIR}/native/compiler/cpp_codegen_pieces.inc"
    "${CMAKE_CURRENT_SOURCE_DIR}/native/compiler/cpp_codegen_split.inc"
    "${CMAKE_CURRENT_SOURCE_DIR}/native/compiler/cpp_codegen_vectors.inc"
    "${CMAKE_CURRENT_SOURCE_DIR}/native/compiler/cpp_codegen_bus.inc"
    "${CMAKE_CURRENT_SOURCE_DIR}/native/compiler/cpp_codegen_coverage.inc")
  add_executable(velosim_cc native/compiler/main.cpp)
  target_include_directories(velosim_cc PRIVATE "${CMAKE_BINARY_DIR}/generated")
  target_link_libraries(velosim_cc PRIVATE velosim_compiler velosim_messages)
  if(MSVC)
    target_compile_options(velosim_compiler PRIVATE /W4)
    target_compile_options(velosim_cc PRIVATE /W4)
  else()
    target_compile_options(velosim_compiler PRIVATE -Wall -Wextra)
    target_compile_options(velosim_cc PRIVATE -Wall -Wextra)
  endif()
  # Reports on the coverage data that generated models write.
  add_executable(velosim_coverage native/coverage/velosim_coverage.cpp)
  target_include_directories(velosim_coverage PRIVATE native/compiler)
  target_link_libraries(velosim_coverage PRIVATE velosim_messages Threads::Threads)
  if(MSVC)
    target_compile_options(velosim_coverage PRIVATE /W4)
  else()
    target_compile_options(velosim_coverage PRIVATE -Wall -Wextra)
  endif()
  # Compiles a generated model as several files at once, for scripts that call the C++ compiler themselves.
  add_executable(velosim_build native/compiler/velosim_build.cpp native/compiler/model_build.cpp native/compiler/object_store.cpp native/compiler/cpp_pieces.cpp)
  target_compile_features(velosim_build PRIVATE cxx_std_20)
  find_package(Threads REQUIRED)
  target_include_directories(velosim_build PRIVATE "${CMAKE_BINARY_DIR}/generated")
  target_link_libraries(velosim_build PRIVATE velosim_messages Threads::Threads)
  install(TARGETS velosim_cc velosim_coverage velosim_build RUNTIME DESTINATION bin)
  if(BUILD_TESTING)
    # The frontend subdirectory excludes its CLI and tools from the
    # default graph, but still registers this executable with CTest.
    if(TARGET vfe_cpp_tests)
      add_custom_target(velosim_frontend_checks ALL DEPENDS vfe_cpp_tests)
    endif()
    # Consume a packed C# graph directly without parsing the source again.
    add_executable(velosim_csharp_uhdm tests/native/csharp_uhdm.cpp)
    target_link_libraries(velosim_csharp_uhdm PRIVATE velosim_compiler velosim_messages)
    add_dependencies(velosim_csharp_uhdm velosim_coverage velosim_build)
    set(VELOSIM_CSHARP_CLI "" CACHE FILEPATH "Optional C# front end, vfe-cs or vfe-cs.dll, for packed graph qualification")
    set(VELOSIM_CSHARP_DOTNET "dotnet" CACHE STRING "Host for vfe-cs.dll, unused with vfe-cs")
    if(VELOSIM_CSHARP_CLI AND UNIX)
      add_test(NAME compiler_csharp_packed COMMAND "${CMAKE_COMMAND}"
        "-DCLI=${VELOSIM_CSHARP_CLI}" "-DDOTNET=${VELOSIM_CSHARP_DOTNET}"
        "-DREADER=$<TARGET_FILE:velosim_csharp_uhdm>" "-DCXX=${CMAKE_CXX_COMPILER}"
        "-DHOST=${CMAKE_CURRENT_SOURCE_DIR}/tests/native/csharp_host.cpp"
        "-DRUNTIME=${CMAKE_CURRENT_SOURCE_DIR}/native/compiler" "-DOUTPUT=${CMAKE_BINARY_DIR}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/csharp_packed.cmake")
      set_tests_properties(compiler_csharp_packed PROPERTIES TIMEOUT 3200)
      # On its own, so that CTest reports it as skipped and not as passed when SystemC isn't installed.
      add_test(NAME compiler_csharp_systemc COMMAND "${CMAKE_COMMAND}"
        "-DCLI=${VELOSIM_CSHARP_CLI}" "-DDOTNET=${VELOSIM_CSHARP_DOTNET}"
        "-DREADER=$<TARGET_FILE:velosim_csharp_uhdm>" "-DCXX=${CMAKE_CXX_COMPILER}"
        "-DHOST=${CMAKE_CURRENT_SOURCE_DIR}/tests/native/csharp_host.cpp"
        "-DRUNTIME=${CMAKE_CURRENT_SOURCE_DIR}/native/compiler" "-DOUTPUT=${CMAKE_BINARY_DIR}"
        -DVELOSIM_CSHARP_PROBES=systemc -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/csharp_packed.cmake")
      set_tests_properties(compiler_csharp_systemc PROPERTIES TIMEOUT 600 SKIP_REGULAR_EXPRESSION "skipped: no SystemC library")
      add_test(NAME compiler_csharp_coverage COMMAND "${CMAKE_COMMAND}"
        "-DCLI=${VELOSIM_CSHARP_CLI}" "-DDOTNET=${VELOSIM_CSHARP_DOTNET}"
        "-DREADER=$<TARGET_FILE:velosim_csharp_uhdm>" "-DTOOL=$<TARGET_FILE:velosim_coverage>"
        "-DCXX=${CMAKE_CXX_COMPILER}" "-DRUNTIME=${CMAKE_CURRENT_SOURCE_DIR}/native/compiler"
        "-DOUTPUT=${CMAKE_BINARY_DIR}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/coverage_report.cmake")
      set_tests_properties(compiler_csharp_coverage PROPERTIES TIMEOUT 300)
      # Check the packed-string conversion used by C# graph consumers
      # against a bit-at-a-time oracle, including partial high bytes.
      add_executable(velosim_csharp_string_words tests/native/csharp_string_words.cpp)
      target_include_directories(velosim_csharp_string_words PRIVATE native/compiler)
      target_compile_features(velosim_csharp_string_words PRIVATE cxx_std_20)
      add_test(NAME compiler_csharp_string_words COMMAND velosim_csharp_string_words)
    else()
      # Hundreds of tests are missing here. Say so in every run instead of leaving them out silently.
      add_test(NAME compiler_csharp_packed COMMAND "${CMAKE_COMMAND}" -E echo
        "skipped: needs VELOSIM_CSHARP_CLI and a Unix system")
      set_tests_properties(compiler_csharp_packed PROPERTIES SKIP_REGULAR_EXPRESSION "^skipped: ")
    endif()
    add_executable(velosim_solver_tests tests/native/solver_tests.cpp)
    target_link_libraries(velosim_solver_tests PRIVATE velosim_compiler)
    add_test(NAME compiler_solver COMMAND velosim_solver_tests)
    add_executable(velosim_compiler_tests tests/native/compiler_tests.cpp)
    target_link_libraries(velosim_compiler_tests PRIVATE velosim_compiler)
    if(WIN32)
      target_link_options(velosim_compiler_tests PRIVATE "LINKER:/STACK:16777216")
    endif()
    add_test(NAME compiler_codegen COMMAND velosim_compiler_tests)
    # These read designs that only some machines have. compiler_codegen passes without them.
    foreach(design riscue_soc png_axi)
      add_test(NAME compiler_${design} COMMAND velosim_compiler_tests ${design}_if_present)
      set_tests_properties(compiler_${design} PROPERTIES SKIP_REGULAR_EXPRESSION "skip: ")
    endforeach()
    add_executable(velosim_readmem_tests tests/native/readmem_tests.cpp)
    target_include_directories(velosim_readmem_tests PRIVATE native/compiler)
    target_compile_features(velosim_readmem_tests PRIVATE cxx_std_20)
    add_test(NAME compiler_readmem COMMAND velosim_readmem_tests)
    add_executable(velosim_processor_tests tests/native/processor_tests.cpp)
    target_include_directories(velosim_processor_tests PRIVATE native/compiler)
    target_compile_features(velosim_processor_tests PRIVATE cxx_std_20)
    add_test(NAME compiler_processor COMMAND velosim_processor_tests)
    add_executable(velosim_dist_tests tests/native/dist_tests.cpp)
    target_include_directories(velosim_dist_tests PRIVATE native/compiler)
    target_compile_features(velosim_dist_tests PRIVATE cxx_std_20)
    add_test(NAME compiler_dist COMMAND velosim_dist_tests)
    add_test(NAME compiler_display_patterns COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/display-patterns"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/display_patterns.cmake")
    add_test(NAME compiler_scheduled_delays COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/scheduled-delays"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/scheduled_delays.cmake")
    add_test(NAME compiler_sequence_paths COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/sequence-paths"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/sequence_paths.cmake")
    foreach(contract signed_div live_input countbits countbits_four integral_power)
      add_test(NAME compiler_${contract} COMMAND ${CMAKE_COMMAND}
        "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/${contract}-test"
        "-DMODE_FLAGS=$<$<STREQUAL:${contract},countbits_four>:--4state>"
        "-DCASE=${contract}" "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/model_contract.cmake")
    endforeach()
    add_test(NAME compiler_dependent_types COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/dependent-types-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/dependent_types.cmake")
    add_test(NAME compiler_task_copyback COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/task-copyback-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/task_copyback.cmake")
    add_test(NAME compiler_extern_specialization COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/extern-specialization-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/extern_specialization.cmake")
    add_test(NAME compiler_static_identity COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/static-identity-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/static_identity.cmake")
    add_test(NAME compiler_package_self_type COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/package-self-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/package_self_type.cmake")
    add_test(NAME compiler_scoped_handle COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/scoped-handle-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/scoped_handle.cmake")
    add_test(NAME compiler_partial_stream COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/stream-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/partial_stream.cmake")
    add_test(NAME compiler_comb_chunks COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/comb-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/comb_chunks.cmake")
    add_test(NAME compiler_relative_wait COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/relative-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/relative_wait.cmake")
    add_test(NAME compiler_conditional_wait COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/condition-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/conditional_wait.cmake")
    add_test(NAME compiler_fork_join COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/fork-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/fork_join.cmake")
    add_test(NAME compiler_monitor COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/monitor-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/monitor.cmake")
    add_test(NAME compiler_clock_calendar COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/calendar-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/clock_calendar.cmake")
    add_test(NAME compiler_modport_alias COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/modport-alias-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/modport_alias.cmake")
    add_test(NAME compiler_library_deck COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/library-deck-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/library_deck.cmake")
    add_test(NAME compiler_initial_edges COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/initial-edges-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/initial_edges.cmake")
    add_test(NAME compiler_sva_actions COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/sva-actions-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/sva_actions.cmake")
    add_test(NAME compiler_indexed_updates COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/indexed-updates-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/indexed_updates.cmake")
    add_test(NAME compiler_scope_constraints COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/scope-constraints-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/scope_constraints.cmake")
    add_test(NAME compiler_handle_constraints COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/handle-constraints-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/handle_constraints.cmake")
    add_test(NAME compiler_caller_constraints COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/caller-constraints-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/caller_constraints.cmake")
    add_test(NAME compiler_enum_constraints COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/enum-constraints-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/enum_constraints.cmake")
    add_test(NAME compiler_sized_constraints COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/sized-constraints-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/sized_constraints.cmake")
    add_test(NAME compiler_object_random COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/object-random-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/object_random.cmake")
    add_test(NAME compiler_inertial COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/inertial-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/inertial.cmake")
    add_test(NAME compiler_class_output COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/class-output-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/class_output.cmake")
    add_test(NAME compiler_strong_eventually COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/strong-eventually-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/strong_eventually.cmake")
    add_test(NAME compiler_delayed_edges COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/delayed-edges-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/delayed_edges.cmake")
    add_test(NAME compiler_oscillators COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/oscillators-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/oscillators.cmake")
    add_test(NAME compiler_child_delays COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/child-delays-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/child_delays.cmake")
    add_test(NAME compiler_nested_sequences COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/nested-sequences-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/nested_sequences.cmake")
    add_test(NAME compiler_display_scope COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/display-scope-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/display_scope.cmake")
    add_test(NAME compiler_class_handle COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/class-handle-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/class_handle.cmake")
    add_test(NAME compiler_root_selection COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/root-test"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/root_selection.cmake")
    add_test(NAME compiler_waveforge COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/waveforge-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/waveforge.cmake")
    set_tests_properties(compiler_waveforge PROPERTIES TIMEOUT 4200)
    add_test(NAME compiler_binary COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/binary-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/binary.cmake")
    set_tests_properties(compiler_binary PROPERTIES TIMEOUT 7200)
    add_test(NAME compiler_patterns COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/patterns-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/patterns.cmake")
    add_test(NAME compiler_context COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/context-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/context.cmake")
    add_test(NAME compiler_cpu_setting COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/cpu-setting-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/cpu_setting.cmake")
    add_executable(velosim_pieces_tests tests/native/pieces_tests.cpp native/compiler/cpp_pieces.cpp)
    target_include_directories(velosim_pieces_tests PRIVATE native/compiler)
    target_compile_features(velosim_pieces_tests PRIVATE cxx_std_20)
    add_test(NAME compiler_pieces COMMAND velosim_pieces_tests "${CMAKE_CURRENT_SOURCE_DIR}/native/compiler/velosim_verilated.hpp")
    add_test(NAME compiler_model_build COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/model-build-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/model_build.cmake")
    set_tests_properties(compiler_model_build PROPERTIES TIMEOUT 1200)
    add_executable(velosim_object_store_tests tests/native/object_store_tests.cpp native/compiler/object_store.cpp
      native/compiler/generator_cache.cpp)
    target_include_directories(velosim_object_store_tests PRIVATE native/compiler)
    target_compile_features(velosim_object_store_tests PRIVATE cxx_std_20)
    target_link_libraries(velosim_object_store_tests PRIVATE Threads::Threads)
    add_test(NAME compiler_object_store COMMAND velosim_object_store_tests "${CMAKE_CURRENT_BINARY_DIR}/object-store-test")
    add_test(NAME compiler_object_cache COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/object-cache-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/object_cache.cmake")
    set_tests_properties(compiler_object_cache PROPERTIES TIMEOUT 1800)
    add_test(NAME compiler_messages COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/model-build-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/messages.cmake")
    set_tests_properties(compiler_messages PROPERTIES TIMEOUT 1200)
    add_test(NAME compiler_deep_nesting COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/deep-nesting-test"
      "-DEXT=${CMAKE_EXECUTABLE_SUFFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/deep_nesting.cmake")
    set_tests_properties(compiler_deep_nesting PROPERTIES TIMEOUT 1200)
    add_test(NAME compiler_timescale COMMAND ${CMAKE_COMMAND}
      "-DCC_MODEL=$<TARGET_FILE:velosim_cc>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/timescale-test"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/native/timescale.cmake")
    add_executable(velosim_four_state_tests tests/native/four_state_tests.cpp)
    target_include_directories(velosim_four_state_tests PRIVATE native/compiler)
    target_compile_features(velosim_four_state_tests PRIVATE cxx_std_20)
    add_test(NAME four_state_truth_table COMMAND velosim_four_state_tests)
    add_executable(velosim_coro_runtime_tests tests/native/coro_runtime_tests.cpp)
    target_include_directories(velosim_coro_runtime_tests PRIVATE native/compiler)
    target_compile_features(velosim_coro_runtime_tests PRIVATE cxx_std_20)
    add_test(NAME coro_runtime_tests COMMAND velosim_coro_runtime_tests)
    add_executable(velosim_vpi_timer_tests tests/native/vpi_timer_tests.cpp)
    target_include_directories(velosim_vpi_timer_tests PRIVATE native/compiler)
    target_compile_features(velosim_vpi_timer_tests PRIVATE cxx_std_20)
    add_test(NAME vpi_timer_tests COMMAND velosim_vpi_timer_tests)
    # Tests compile for real, without objects of earlier builds. compiler_object_cache has a cache of its own.
    get_property(velosim_tests DIRECTORY PROPERTY TESTS)
    set_property(TEST ${velosim_tests} APPEND PROPERTY ENVIRONMENT VELOSIM_CACHE_SIZE=0)
  endif()
endif()
if(VELOSIM_BUILD_GPU)
  add_subdirectory(native/gpu)
endif()
install(TARGETS velosim_ir velosim_scheduler velosim_vpi velosim_dram velosim_uart velosim_spi_flash velosim_axi4lite velosim_cosim_isolated velosim_cosim_worker LIBRARY DESTINATION lib ARCHIVE DESTINATION lib RUNTIME DESTINATION bin)
install(FILES native/include/velosim.h DESTINATION include)
install(FILES native/rtl/runtime.h native/rtl/external_model.h native/rtl/vpi_user.h native/cosim/velosim_cosim.h native/cosim/velosim_cosim_host.hpp native/cosim/velosim_cosim_shm.h native/cosim/velosim_cosim_isolated.hpp DESTINATION include/velosim)
install(FILES native/cosim/models/static_dram.hpp native/cosim/models/static_uart.hpp native/cosim/models/static_spi_flash.hpp native/cosim/models/static_axi4lite_slave.hpp DESTINATION include/velosim/models)
