cmake_minimum_required(VERSION 3.25)
project(velosim_gpu LANGUAGES CXX)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 20)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  set(CMAKE_CXX_EXTENSIONS OFF)
endif()

option(VELOSIM_GPU_WITH_WGPU "Link wgpu-native for direct Vulkan/DX12/Metal compute dispatch" OFF)
set(VELOSIM_WGPU_PREFIX "" CACHE PATH "Install prefix containing include/webgpu/webgpu.h and lib/libwgpu_native")

add_library(velosim_gpu STATIC
  src/ir.cpp
  src/soa_batch.cpp
  src/wgsl_emitter.cpp
  src/wgpu_runner.cpp
)
target_include_directories(velosim_gpu PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)
if(TARGET velosim_options)
  target_link_libraries(velosim_gpu PRIVATE velosim_options)
endif()

if(VELOSIM_GPU_WITH_WGPU)
  find_path(VELOSIM_WGPU_INCLUDE_DIR webgpu/webgpu.h
    HINTS "${VELOSIM_WGPU_PREFIX}/include"
  )
  find_library(VELOSIM_WGPU_LIBRARY NAMES wgpu_native
    HINTS "${VELOSIM_WGPU_PREFIX}/lib" "${VELOSIM_WGPU_PREFIX}"
  )
  if(NOT VELOSIM_WGPU_INCLUDE_DIR OR NOT VELOSIM_WGPU_LIBRARY)
    message(FATAL_ERROR "VELOSIM_GPU_WITH_WGPU=ON but wgpu-native was not found. Set -DVELOSIM_WGPU_PREFIX=/path/to/wgpu-native.")
  endif()
  target_compile_definitions(velosim_gpu PRIVATE VELOSIM_GPU_HAS_WGPU=1)
  target_include_directories(velosim_gpu PRIVATE "${VELOSIM_WGPU_INCLUDE_DIR}")
  target_link_libraries(velosim_gpu PRIVATE "${VELOSIM_WGPU_LIBRARY}")
endif()

add_executable(velosim-gpu-emit src/cli_main.cpp)
target_link_libraries(velosim-gpu-emit PRIVATE velosim_gpu)
if(TARGET velosim_options)
  target_link_libraries(velosim-gpu-emit PRIVATE velosim_options)
endif()

# Runs the C++ that VeloSim generates on a GPU, through its LLVM IR. See README.md.
add_executable(velosim-gpu-model model/main.cpp model/llvm_ir.cpp model/interpret.cpp model/to_wgsl.cpp model/device.cpp)
if(TARGET velosim_options)
  target_link_libraries(velosim-gpu-model PRIVATE velosim_options)
endif()
if(VELOSIM_GPU_WITH_WGPU)
  target_compile_definitions(velosim-gpu-model PRIVATE VELOSIM_GPU_HAS_WGPU=1)
  target_include_directories(velosim-gpu-model PRIVATE "${VELOSIM_WGPU_INCLUDE_DIR}")
  target_link_libraries(velosim-gpu-model PRIVATE "${VELOSIM_WGPU_LIBRARY}")
endif()

include(CTest)
if(BUILD_TESTING)
  add_executable(velosim_gpu_tests tests/gpu_batch_tests.cpp)
  target_link_libraries(velosim_gpu_tests PRIVATE velosim_gpu)
  target_include_directories(velosim_gpu_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../rtl")
  if(TARGET velosim_options)
    target_link_libraries(velosim_gpu_tests PRIVATE velosim_options)
  endif()
  set(VELOSIM_GPU_FIXTURE "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/fixtures/structural/velosim-bit-register.rtl.json")
  if(EXISTS "${VELOSIM_GPU_FIXTURE}")
    add_test(NAME gpu_batch COMMAND velosim_gpu_tests "${VELOSIM_GPU_FIXTURE}")
  else()
    add_test(NAME gpu_batch COMMAND velosim_gpu_tests)
  endif()
  # The test takes LLVM IR, so it needs Clang, and the map functions of libstdc++.
  if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_test(NAME gpu_model_ops COMMAND "${CMAKE_COMMAND}" -DCXX=${CMAKE_CXX_COMPILER} -DTOOL=$<TARGET_FILE:velosim-gpu-model>
      -DRUNTIME=${CMAKE_CURRENT_SOURCE_DIR}/../compiler -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/model_ops.cpp
      -DOUT=${CMAKE_CURRENT_BINARY_DIR}/model_ops -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/model_ops.cmake")
    if(TARGET velosim_csharp_uhdm)
      add_test(NAME gpu_model_design COMMAND "${CMAKE_COMMAND}" -DCXX=${CMAKE_CXX_COMPILER} -DTOOL=$<TARGET_FILE:velosim-gpu-model>
        -DREADER=$<TARGET_FILE:velosim_csharp_uhdm> -DRUNTIME=${CMAKE_CURRENT_SOURCE_DIR}/../compiler
        -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/model_design.sv -DOUT=${CMAKE_CURRENT_BINARY_DIR}/model_design
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/model_design.cmake")
      add_test(NAME gpu_executive COMMAND "${CMAKE_COMMAND}" -DCXX=${CMAKE_CXX_COMPILER} -DTOOL=$<TARGET_FILE:velosim-gpu-model>
        -DREADER=$<TARGET_FILE:velosim_csharp_uhdm> -DRUNTIME=${CMAKE_CURRENT_SOURCE_DIR}/../compiler
        -DHOST=${CMAKE_CURRENT_SOURCE_DIR}/../../tests/native/csharp_host.cpp
        -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/executive -DOUT=${CMAKE_CURRENT_BINARY_DIR}/executive
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/executive.cmake")
      set_tests_properties(gpu_model_design gpu_executive PROPERTIES SKIP_REGULAR_EXPRESSION "SKIPPED")
    endif()
  endif()
endif()

install(TARGETS velosim-gpu-emit velosim-gpu-model RUNTIME DESTINATION bin)
install(DIRECTORY include/velosim_gpu DESTINATION include)
