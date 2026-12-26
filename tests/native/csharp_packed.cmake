# VSIM-M10-QUAL-168. Run the C# writer, packed reader and emitted model
# in a fresh directory. No source is supplied to the graph consumer.
cmake_minimum_required(VERSION 3.22)
foreach(input IN ITEMS CLI READER HOST RUNTIME OUTPUT CXX DOTNET)
  if(NOT DEFINED ${input})
    message(FATAL_ERROR "Missing ${input}")
  endif()
endforeach()
if(NOT IS_DIRECTORY "${OUTPUT}" OR NOT IS_DIRECTORY "${RUNTIME}")
  message(FATAL_ERROR "Expected existing build and runtime directories")
endif()
string(RANDOM LENGTH 16 nonce)
set(work "${OUTPUT}/csharp-${nonce}")
if(EXISTS "${work}")
  message(FATAL_ERROR "Run path collision")
endif()
file(MAKE_DIRECTORY "${work}")

# A Windows .NET build can drive a Linux simulation under WSL.
function(managed_path result path)
  if(UNIX AND DOTNET MATCHES "[.]exe$")
    execute_process(COMMAND wslpath -w "${path}" OUTPUT_VARIABLE path
      OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
  endif()
  set(${result} "${path}" PARENT_SCOPE)
endfunction()
managed_path(cli_path "${CLI}")
include("${CMAKE_CURRENT_LIST_DIR}/csharp_limits.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/csharp_registry.cmake")
foreach(probe IN LISTS selected_probes)
  if(probe STREQUAL "systemc")
    find_path(systemc_include systemc PATHS "$ENV{SYSTEMC_INCLUDE}" "$ENV{SYSTEMC}/include" /usr/include /usr/local/include NO_DEFAULT_PATH)
    file(GLOB systemc_multiarch LIST_DIRECTORIES true "/usr/lib/*-linux-gnu")
    find_library(systemc_library systemc PATHS "$ENV{SYSTEMC_LIBDIR}" "$ENV{SYSTEMC}/lib" ${systemc_multiarch} /usr/lib /usr/local/lib NO_DEFAULT_PATH)
    if(NOT systemc_include OR NOT systemc_library)
      message(STATUS "C# SystemC module skipped: no SystemC library")
      continue()
    endif()
  endif()
  set(dir "${work}/${probe}")
  file(MAKE_DIRECTORY "${dir}")
  managed_path(graph "${dir}/input.uhdm")
  managed_path(source "${CMAKE_CURRENT_LIST_DIR}/csharp_${probe}.sv")
  if(probe STREQUAL "protected")
    # Only the managed process needs the synthetic test key, including
    # dotnet.exe launched across WSL. Never reuse an unprotected cache.
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env "VFE_PROTECT_KEY=demo-key"
      "WSLENV=VFE_PROTECT_KEY:$ENV{WSLENV}" "${DOTNET}" "${cli_path}" --protect-ids --uhdm "${graph}" "${source}"
      TIMEOUT 180 COMMAND_ERROR_IS_FATAL ANY)
  elseif(probe MATCHES "^(vpiobjects|vpilate|vpimemory|tiedvpi|wavecontrol|rootaccess|tiedroot)$")
    managed_path(comments "${dir}/source.meta")
    execute_process(COMMAND "${DOTNET}" "${cli_path}" --no-skip-identical --uhdm "${graph}" --metacomments "${comments}" "${source}"
      TIMEOUT 180 COMMAND_ERROR_IS_FATAL ANY)
  elseif(probe STREQUAL "widewaits" AND CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    # Clang reads wide values with vector instructions only where the processor may have them.
    set(native_flags -march=native)
  elseif(probe STREQUAL "timeliterals")
    execute_process(COMMAND "${DOTNET}" "${cli_path}" --no-skip-identical --timescale 1ns/1ns --uhdm "${graph}" "${source}"
      TIMEOUT 180 COMMAND_ERROR_IS_FATAL ANY)
  elseif(probe STREQUAL "consttext")
    execute_process(COMMAND "${DOTNET}" "${cli_path}" --no-skip-identical --uhdm "${graph}" "${source}"
      TIMEOUT 180 COMMAND_ERROR_IS_FATAL ANY ERROR_VARIABLE messages)
    string(REPLACE "\r\n" "\n" messages "${messages}")
    if(NOT messages STREQUAL "-Info: \"          5\"\n-Info: \"          4\"\n")
      message(FATAL_ERROR "Incorrect elaboration displays ${messages}")
    endif()
  elseif(probe STREQUAL "badprocstmt")
    execute_process(COMMAND "${DOTNET}" "${cli_path}" --no-skip-identical --uhdm "${graph}" "${source}"
      TIMEOUT 180 RESULT_VARIABLE cli_rc ERROR_VARIABLE cli_err)
    if(cli_rc STREQUAL "0" OR
       NOT cli_err MATCHES "VFE_UNSUPPORTED_PROCEDURAL_ASSIGN")
      message(FATAL_ERROR "Procedural assign to part of a variable accepted or misreported ${cli_rc} ${cli_err}")
    endif()
    message(STATUS "C# badprocstmt rejected at elaboration with exit ${cli_rc}")
    continue()
  elseif(probe STREQUAL "badrecordqueue")
    execute_process(COMMAND "${DOTNET}" "${cli_path}" --no-skip-identical --uhdm "${graph}" "${source}"
      TIMEOUT 180 RESULT_VARIABLE cli_rc ERROR_VARIABLE cli_err)
    if(cli_rc STREQUAL "0" OR NOT cli_err MATCHES "VFE_STRUCT_CONCATENATION .*csharp_badrecordqueue.sv:10 ")
      message(FATAL_ERROR "Concatenation as a structure accepted or misreported ${cli_rc} ${cli_err}")
    endif()
    message(STATUS "C# badrecordqueue rejected at elaboration with exit ${cli_rc}")
    continue()
  elseif(probe STREQUAL "badargs")
    execute_process(COMMAND "${DOTNET}" "${cli_path}" --no-skip-identical --uhdm "${graph}" "${source}"
      TIMEOUT 180 RESULT_VARIABLE cli_rc ERROR_VARIABLE cli_err)
    if(cli_rc STREQUAL "0" OR
       NOT cli_err MATCHES "VFE_INVALID_CALL_ARGUMENT" OR
       NOT cli_err MATCHES "VFE_UNSUPPORTED_NET_ALIAS")
      message(FATAL_ERROR "Invalid call arguments or net alias accepted or misreported ${cli_rc} ${cli_err}")
    endif()
    message(STATUS "C# badargs rejected at elaboration with exit ${cli_rc}")
    continue()
  else()
    execute_process(COMMAND "${DOTNET}" "${cli_path}" --no-skip-identical --uhdm "${graph}" "${source}"
      TIMEOUT 180 COMMAND_ERROR_IS_FATAL ANY)
  endif()
  if(probe STREQUAL "forevernested")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_forevernested.sv:4:5 FOREVER_EXIT" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Nested break incorrectly accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# nested break does not exit forever")
    continue()
  endif()
  if(probe STREQUAL "badroot")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "unsupported hierarchical reference '[$]root[.]shadow[.]value' at line 8" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Root path miss incorrectly resolved or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# invalid root path rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "missingqueue")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_missingqueue.sv:6:[0-9]+ sequence input data: missing actual and default" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Missing queue accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# missing queue input rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "purewidth")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "missing or incompatible implementation of Port::read" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Incompatible pure override accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# incompatible pure method rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "livehelper")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "unresolved reference 'T::x'" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Live invalid helper accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# live invalid specialization rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badtypednew")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badtypednew.sv:8:9 both extends arguments and explicit super.new" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Double base constructor accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# conflicting base constructor calls rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "coro_4state_reject")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h" --four-state
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "unsupported statement|VSIM_UNSUPPORTED" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Four-state coroutine accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# four-state coroutine rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "baddefault")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_baddefault.sv:7:11 CLASS_VIRTUAL_NEW" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Live invalid default accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# live invalid template default rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badextent")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badextent.sv:3:[1-9][0-9]* VSIM_TYPE_RANGE" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Oversized member accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# oversized record field rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badseed")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badseed.sv:5:7 RANDOM_SEED" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Literal seed accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# literal seed rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "functioncycle")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_functioncycle.sv:11:10 RAND_FUNCTION_CALL" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Cyclic method accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# cyclic method rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badrealkey")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badrealkey.sv:9:13 WILDCARD_KEY" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Real key accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# real key rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badwild")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badwild.sv:6:12 WILDCARD_CURSOR" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Untyped cursor accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# wildcard cursor rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badcheck")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badcheck.sv:9:9 RAND_ACTIVATION" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Numeric activation accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# numeric activation rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badquotient")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badquotient.sv:11:8 unsupported dependent or unbounded array constraint" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Disjoint numerator accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# disjoint numerator rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badchain")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badchain.sv:13:10 RAND_SOLVE_CHAIN: cyclic solve order" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Cyclic solve order accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# cyclic solve order rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badshiftlimit")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badshiftlimit.sv:10:9 RAND_SHIFT_LIMIT" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Oversized shift target accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# oversized shift target rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badcontractclass")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badcontractclass.sv:15:1 missing or incompatible implementation of Writable::write" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Class signature accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# class signature rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badtable")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badtable.sv:3:7 RAND_ARRAY_INIT" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "badtable accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# badtable rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badgrowth")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badgrowth.sv:10:9 unsupported dependent or unbounded array constraint" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "badgrowth accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# badgrowth rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badgrid")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badgrid.sv:29:5 unsupported dependent or unbounded array constraint" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "badgrid accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# badgrid rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badalloc")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badalloc.sv:6:7 expected a compatible array or positional" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "badalloc accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# badalloc rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badpackedset")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badpackedset.sv:27:9 class randomization requires constraint solving: RAND_DOMAIN 'range_c'" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "badpackedset accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# badpackedset rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badrowdomain")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badrowdomain.sv:11:10 unsupported dependent or unbounded array constraint" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "badrowdomain accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# badrowdomain rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badguardtree")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badguardtree.sv:2:1 RAND_GUARD_TREE: expected independent literal pins and simple fields" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "badguardtree accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# badguardtree rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badelementorder")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badelementorder.sv:11:10 class randomization requires constraint solving: RAND_ELEMENT_CYCLE 'Cycle'" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "badelementorder accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# badelementorder rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "baddomain")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "VSIM_UNSUPPORTED .*csharp_baddomain.sv:8:10 incompatible associative assignment domains"
        OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Lossy map assignment accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# incompatible map domains rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badoverlay")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "VSIM_UNSUPPORTED .*csharp_badoverlay.sv:8:30 bounded associative memory file output"
        OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Sparse output bounds ignored or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# bounded sparse memory output rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badretained")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badretained.sv:16:9 CLASS_HANDLE_ORDER" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "badretained accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# badretained rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badshared")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badshared.sv:11:5 RAND_CONSTRAINT_MODE" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Shared cyclic activation accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# shared cyclic activation rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badpure")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badpure.sv:7:13 CLASS_VIRTUAL_NEW" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Virtual class construction accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# virtual class construction rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badfork")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badfork.sv:6:7 FORK_FRAME" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Detached local accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# unsupported detached frame rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "proctimed")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_proctimed.sv:6:7 PROCESS_CONTEXT" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Timed process accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# timed process rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badmode")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badmode.sv:10:9 RAND_CONSTRAINT_MODE" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Invalid mode setter accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# mode setter used as value rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "largecycle")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_largecycle.sv:8:9 RAND_CYCLE_SIZE" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Cyclic draw restrictions bypassed or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# ${probe} rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "impure")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_impure.sv:13:.*RAND_SCOPED" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Impure getter was not rejected at its source ${rc} ${diag}")
    endif()
    message(STATUS "C# impure getter rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "badforce")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_badforce.sv:6:.*live force requires" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Live concatenation force accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# live concatenation force rejected with exit 4")
    continue()
  endif()
  if(probe STREQUAL "baddisable")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "4" OR NOT diag MATCHES "csharp_baddisable.sv:9:.*DISABLE_TARGET" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Cross-process disable accepted or misreported ${rc} ${diag}")
    endif()
    message(STATUS "C# cross-process disable rejected with exit 4")
    continue()
  endif()
  set(emission)
  set(native_flags)
  set(probe_host "${HOST}")
  if(probe STREQUAL "publicflat")
    set(emission --public-flat-rw)
    get_filename_component(src "${HOST}" DIRECTORY)
    set(probe_host "${src}/csharp_vpi_host.cpp")
  elseif(probe MATCHES "^(vpiobjects|vpilate|vpimemory|tiedvpi|wavecontrol)$")
    # Its C++ is the whole program, built against the two standard VPI header names.
    set(emission --vpi VeloSim --metacomments "${dir}/source.meta" --public-params)
    if(probe STREQUAL "wavecontrol")
      list(APPEND emission --trace)
    endif()
    set(native_flags -DVELOSIM_VPI_OBJECTS)
    set(probe_host)
    foreach(header IN ITEMS vpi_user.h sv_vpi_user.h)
      file(WRITE "${dir}/${header}" "#pragma once\n#include \"velosim_vpi_decls.h\"\n")
    endforeach()
  elseif(probe STREQUAL "systemc")
    # Its C++ is the program around two SystemC modules of the same design, each with its own pin types.
    set(emission --trace --systemc Vplain "${dir}/Vplain.h")
    file(MAKE_DIRECTORY "${dir}/pins")
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/pins/Vt.h" --trace --systemc Vpins "${dir}/Vpins.h"
      --pins-sc-biguint --pins-sc-uint --pins-sc-uint-bool TIMEOUT 180 COMMAND_ERROR_IS_FATAL ANY)
    # SystemC links only with programs that name the C++ standard that the library was built for.
    file(STRINGS "${systemc_library}" standard REGEX "sc_api_version_[a-z0-9_]*cxx[0-9]+L" LIMIT_COUNT 1)
    string(REGEX REPLACE ".*cxx([0-9]+L).*" "\\1" standard "${standard}")
    set(native_flags "-DSC_CPLUSPLUS=${standard}")
    if(NOT systemc_include STREQUAL "/usr/include") # Naming it again would reorder the standard headers.
      list(APPEND native_flags -isystem "${systemc_include}")
    endif()
    set(probe_host)
  elseif(probe MATCHES "^(rootaccess|tiedroot)$")
    # Its C++ is the whole program as well.
    set(emission --vpi VeloSim --root-access --metacomments "${dir}/source.meta")
    set(native_flags -DVELOSIM_VPI_OBJECTS)
    set(probe_host)
  elseif(probe MATCHES "^(sinkchain|idleorder|idlestart|idledelay|idlereports|forcegroups)$")
    set(emission --skip-clocked)
  elseif(probe STREQUAL "idlepins")
    set(emission --skip-clocked)
    set(probe_host)
  elseif(probe MATCHES "^(savedmodel|tiedsaved)$")
    set(emission --savable)
    set(probe_host)
  elseif(probe STREQUAL "stream")
    set(startup Vcase___024root__case__Slow.cpp)
    set(emission --split-initial "${startup}" "${dir}")
  elseif(probe STREQUAL "tailseq")
    set(native_flags -fno-inline)
  elseif(probe STREQUAL "timeliterals")
    # The numbers in the graph are fixed, so another scale is refused.
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h" --timescale-override 1ps/1ps
      TIMEOUT 180 RESULT_VARIABLE rc ERROR_VARIABLE diag)
    if(NOT rc STREQUAL "3" OR NOT diag MATCHES "VSIM_TIME_LITERAL_SCALE" OR EXISTS "${dir}/Vt.h")
      message(FATAL_ERROR "Time literals of another scale accepted or misreported ${rc} ${diag}")
    endif()
    set(emission --timescale 1ns/1ns)
  elseif(probe STREQUAL "untimedmailbox")
    set(emission --no-timing)
  elseif(probe STREQUAL "frontfix")
    get_filename_component(src "${HOST}" DIRECTORY)
    set(probe_host "${src}/csharp_frontfix_host.cpp")
  elseif(probe MATCHES "^(changewatch|clockedges|earlywrites|tiedoff|tiedasserts|tiedforce|tiedwrites|tiedexport)$")
    get_filename_component(src "${HOST}" DIRECTORY)
    set(probe_host "${src}/csharp_changewatch_host.cpp")
    set(emission --settle-reads)
  elseif(probe MATCHES "^(sampledclock|fourarrays|fourcalls|elementparts_4state|ownvalues_4state|tied_4state|startclock_4state|outsideindexes_4state|netdrivers_4state|changewaits_4state|plaintypes_4state|forces_4state|files_4state|arrayarguments_4state|arrayresults_4state|assertions_4state|timeformats_4state|mixeddrivers_4state)$")
    get_filename_component(src "${HOST}" DIRECTORY)
    set(probe_host "${src}/csharp_clock_host.cpp")
    if(NOT probe STREQUAL "sampledclock")
      set(emission --four-state)
    endif()
  elseif(probe STREQUAL "unsigned")
    set(emission --no-inline Vcase "${dir}")
    set(native_flags -fno-inline)
  elseif(probe MATCHES "^wavechanges")
    set(emission --trace)
    if(probe MATCHES "_4state$")
      list(APPEND emission --four-state)
    endif()
    set(probe_host "${CMAKE_CURRENT_LIST_DIR}/../../tools/M10Qualification/upstream_host.cpp")
    set(native_flags -DVS_TRACE=1 -DVS_TRACE_FILE="wavechanges.vcd" -DVS_TIMING_LOOP=1 -DVS_SELF_DRIVEN=0
      -DVS_SIM_TIME=1100ULL -DVS_MULT=1ULL)
  elseif(probe MATCHES "_4state$")
    set(emission --four-state)
  elseif(probe STREQUAL "consolidated")
    set(emission --autoflush)
  elseif(probe STREQUAL "manyprocesses")
    set(emission --trace)
  elseif(probe MATCHES "^(settlereads|partlydriven|wakeups|startmarks|startmany)$")
    set(emission --settle-reads)
  elseif(probe STREQUAL "shownblocks")
    set(emission --settle-reads --no-stop-fail)
  elseif(probe STREQUAL "outlinedregs")
    set(emission --no-inline Vcase "${dir}")
  elseif(probe STREQUAL "disableearly")
    set(emission --early-disable-iff)
  elseif(probe STREQUAL "tiedtrace")
    set(emission --trace)
    set(probe_host "${CMAKE_CURRENT_LIST_DIR}/../../tools/M10Qualification/upstream_host.cpp")
    set(native_flags -DVS_TRACE=1 -DVS_TRACE_FILE="tiedtrace.vcd" -DVS_TIMING_LOOP=1 -DVS_SELF_DRIVEN=0
      -DVS_SIM_TIME=1100ULL -DVS_MULT=1ULL)
  elseif(probe STREQUAL "wavescope")
    set(emission --trace --coverage-user --trace-coverage)
    # The campaign host opens the file when the design asks for a dump.
    set(probe_host "${CMAKE_CURRENT_LIST_DIR}/../../tools/M10Qualification/upstream_host.cpp")
    set(native_flags -DVS_TRACE=1 -DVS_TRACE_FILE="wavescope.vcd" -DVS_TIMING_LOOP=1 -DVS_SELF_DRIVEN=1
      -DVS_SIM_TIME=1100ULL -DVS_MULT=1ULL)
  elseif(probe STREQUAL "savestate")
    set(emission --settle-reads --self-driven --save-state)
    set(probe_host "${CMAKE_CURRENT_LIST_DIR}/../../tools/M10Qualification/upstream_host.cpp")
    set(native_flags "-DVS_STATE_FILE=\"state.vcd\"" -DVS_TIMING_LOOP=1 -DVS_SELF_DRIVEN=1 -DVS_SIM_TIME=1100ULL -DVS_MULT=1ULL)
  endif()
  set(reader "${READER}")
  if(probe STREQUAL "deepnest")
    set(reader sh -c "ulimit -s 256 && exec \"$@\"" sh "${READER}")
  endif()
  execute_process(COMMAND ${reader} "${dir}/input.uhdm" "${dir}/Vt.h" ${emission}
    TIMEOUT 180 COMMAND_ERROR_IS_FATAL ANY)
  if(probe STREQUAL "unsigned")
    # Class fragments must contain actual definitions compiled by the host.
    file(GLOB parts "${dir}/Vcase__*.cpp")
    list(LENGTH parts count)
    if(NOT count EQUAL 3)
      message(FATAL_ERROR "Expected three class sources")
    endif()
    file(READ "${dir}/Vt.h" model)
    foreach(part IN LISTS parts)
      get_filename_component(name "${part}" NAME)
      file(READ "${part}" source_text)
      string(FIND "${model}" "#include \"${name}\"" used)
      if(used LESS 0 OR NOT source_text MATCHES "struct cls_")
        message(FATAL_ERROR "Disconnected class source ${part}")
      endif()
    endforeach()
  endif()
  if(probe STREQUAL "stream")
    file(READ "${dir}/Vt.h" model)
    file(READ "${dir}/${startup}" fragment)
    string(FIND "${model}" "#include \"${startup}\"" connected)
    if(connected LESS 0 OR NOT fragment MATCHES "vsim_draw_cat<uint64_t, 7, 3, 32, 0>" OR
       NOT fragment MATCHES "STREAM_OK")
      message(FATAL_ERROR "Missing compiled initial body or destination-width draw")
    endif()
    # An old fragment must block publication even with a fresh header.
    file(SHA256 "${dir}/${startup}" original)
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/retry.h" ${emission}
      TIMEOUT 180 RESULT_VARIABLE stale ERROR_VARIABLE diag)
    file(SHA256 "${dir}/${startup}" preserved)
    if(NOT stale STREQUAL "5" OR NOT original STREQUAL preserved OR EXISTS "${dir}/retry.h")
      message(FATAL_ERROR "Existing startup file was not preserved")
    endif()
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/bad.h"
      --split-initial "invalid.name.cpp" "${dir}" TIMEOUT 180 RESULT_VARIABLE bad ERROR_VARIABLE diag)
    if(NOT bad STREQUAL "4" OR NOT diag MATCHES "invalid initial source filename" OR EXISTS "${dir}/bad.h")
      message(FATAL_ERROR "Invalid fragment basename accepted")
    endif()
  endif()
  file(SHA256 "${dir}/Vt.h" before)
  execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/Vt.h"
    TIMEOUT 180 RESULT_VARIABLE stale ERROR_VARIABLE diag)
  file(SHA256 "${dir}/Vt.h" after)
  if(NOT stale STREQUAL "5" OR NOT diag MATCHES "VSIM_OUTPUT_REQUIRES_NEW_FILE" OR NOT before STREQUAL after)
    message(FATAL_ERROR "Stale output was not protected")
  endif()
  # A probe that imports C functions defines them beside its source.
  set(probe_c_source)
  if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/csharp_${probe}.cpp")
    set(probe_c_source "${CMAKE_CURRENT_LIST_DIR}/csharp_${probe}.cpp")
  endif()
  if(probe STREQUAL "systemc")
    get_filename_component(systemc_dir "${systemc_library}" DIRECTORY)
    list(APPEND probe_c_source "${systemc_library}" "-Wl,-rpath,${systemc_dir}")
  endif()
  # The model repeats every settling that it would skip and stops if a value differs.
  list(APPEND native_flags -DVELOSIM_CHECK_SETTLE)
  execute_process(COMMAND "${CXX}" -std=c++20 -O3 -pthread ${native_flags} "-I${dir}" "-I${RUNTIME}"
    ${probe_host} ${probe_c_source} -o "${dir}/probe" TIMEOUT 360 COMMAND_ERROR_IS_FATAL ANY)
  # Probes that write or read files need isolated working storage for each invocation.
  set(probe_work "${CMAKE_CURRENT_BINARY_DIR}")
  if(probe MATCHES "^(overlay|systemc|wavescope|wavechanges.*|wavecontrol|savestate|tiedtrace)$")
    set(probe_work "${dir}")
  endif()
  set(probe_command "${dir}/probe")
  if(probe STREQUAL "killedwait" AND UNIX)
    # Keeping every killed waiter takes over 1 GB here. A bounded list needs a few MB.
    set(probe_command sh -c "ulimit -v 524288 && exec \"$0\"" "${dir}/probe")
  endif()
  if(probe MATCHES "^(savedmodel|tiedsaved)$")
    list(APPEND probe_command "${dir}/saved.bin")
  elseif(probe STREQUAL "savestate")
    list(APPEND probe_command +state_time=30)
  endif()
  execute_process(COMMAND ${probe_command} WORKING_DIRECTORY "${probe_work}"
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 120)
  string(STRIP "${out}" out)
  if(probe MATCHES "^(startvalues|searchloops|sharedcode|sharedwire|sharedruns|startlatch|portarrays|bitproduct|partloops|directregs|clockedges|earlywrites|idleclocks|idleorder|idlestart|idledelay|idlereports|forcegroups|sinkchain|checkedlogic|farindex)$")
    # A model may have two versions of its settled logic. Kept on either one, it has to do the same.
    foreach(version IN ITEMS checked plain)
      execute_process(COMMAND "${CMAKE_COMMAND}" -E env "VELOSIM_SETTLE=${version}" ${probe_command} WORKING_DIRECTORY "${probe_work}"
        RESULT_VARIABLE pinned_rc OUTPUT_VARIABLE pinned_out ERROR_VARIABLE pinned_err TIMEOUT 120)
      string(STRIP "${pinned_out}" pinned_out)
      if(NOT pinned_rc STREQUAL "${rc}" OR NOT pinned_out STREQUAL "${out}" OR NOT pinned_err STREQUAL "${err}")
        message(FATAL_ERROR "The ${version} version differs: ${pinned_rc} ${pinned_out} ${pinned_err} instead of ${rc} ${out} ${err}")
      endif()
    endforeach()
  endif()
  if(probe STREQUAL "filtered")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FILTERED_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected solver result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "caller")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CALLER_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect caller or receiver binding ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "graph")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "GRAPH_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Object graph or dispatch failure ${rc} ${out} ${err}")
    endif()
    execute_process(COMMAND "${CXX}" -std=c++20 -O3 -pthread "-I${dir}" "-I${RUNTIME}"
      "${CMAKE_CURRENT_LIST_DIR}/csharp_graph_oracle.cpp" -o "${dir}/oracle"
      TIMEOUT 360 COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${dir}/oracle" TIMEOUT 120 COMMAND_ERROR_IS_FATAL ANY)
  elseif(probe STREQUAL "alignment")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ALIGN_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Alignment or disabled-field violation ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "tuple")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TUPLE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Scope tuple or iterator failure ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "scoped")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SCOPED_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Instance binding failure ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "associative")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MAP_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Associative storage or cursor failure ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "widemap")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WIDE_MAP_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wide key alias or failed transaction ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "entries")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ENTRIES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Keyed pattern or modular arithmetic failure ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "iterator")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FOLD_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Iterator projection or local lifetime failure ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "handles")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "HANDLE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Queue handle identity or class alias failure ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "state")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "STATE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Random state replay or bare call failure ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "corrupt")
    string(STRIP "${err}" diagnostic)
    if(NOT rc STREQUAL "1" OR NOT out STREQUAL "" OR NOT diagnostic STREQUAL "VSIM_INVALID_RANDOM_STATE")
      message(FATAL_ERROR "Invalid random state accepted or misreported ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "sets")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SET_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong collection membership ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "choices")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CHOICES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect weighted choice or argument capture ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "joins")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "JOIN_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Invalid interleaving or production control ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "nulldraw")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "NULL_DRAW_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect draw on a nullable handle ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "nullmethod")
    if(NOT rc STREQUAL "1" OR "${out}${err}" MATCHES "UNREACHABLE" OR
       NOT "${out}${err}" MATCHES "csharp_nullmethod.sv:12: Null pointer dereferenced")
      message(FATAL_ERROR "Lost null instance check ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "scopeset")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SCALAR_SET_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Set intersection or failure publication failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "typebase")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TYPE_BASE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Type base or cyclic activation failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "forwarded")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FORWARDED_INPUTS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Forwarded width or local input failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "empty")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "EMPTY_SCOPE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Empty tuple altered state failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "seeded")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SEEDED_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Seed writeback or discarded draw failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "functionbounds")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FUNCTION_BOUNDS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Input ordering or publication failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "binary64")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "BINARY64_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Binary64 check failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "wildsweep")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WILDCARD_SWEEP_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Signed byte sweep failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "wildstate")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WILDCARD_STATE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wildcard state check failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "statecheck")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "STATE_VALIDATION_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "State validation failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "uniqslots")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "UNIQUE_ELEMENTS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unique subset failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "memberread")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MEMBER_STATE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Member capture failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "quotient")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "INHERITED_SIZE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Quotient size failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "resetx")
    # Validate replay as well as variation. No comparison depends on
    # matching the exact random sequence of a reference simulator.
    string(REPEAT "0" 72 zeros)
    string(REPEAT "1" 72 ones)
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL zeros OR NOT err STREQUAL "")
      message(FATAL_ERROR "Default X initialization failed ${rc} ${out} ${err}")
    endif()
    set(samples "")
    foreach(mode IN ITEMS 0 1 2)
      foreach(seed IN ITEMS 1 2 1)
        execute_process(COMMAND "${dir}/probe" "+verilator+rand+reset+${mode}" "+verilator+seed+${seed}"
          RESULT_VARIABLE result OUTPUT_VARIABLE bits ERROR_VARIABLE diagnostic TIMEOUT 120 OUTPUT_STRIP_TRAILING_WHITESPACE)
        string(LENGTH "${bits}" width)
        if(NOT result STREQUAL "0" OR NOT diagnostic STREQUAL "" OR NOT width EQUAL 72 OR
           NOT bits MATCHES "^[01]+$" OR (mode EQUAL 0 AND NOT bits STREQUAL zeros) OR
           (mode EQUAL 1 AND NOT bits STREQUAL ones))
          message(FATAL_ERROR "X reset ${mode} seed ${seed} failed ${result} ${bits} ${diagnostic}")
        endif()
        if(mode EQUAL 2)
          list(APPEND samples "${bits}")
        endif()
      endforeach()
    endforeach()
    list(GET samples 0 first)
    list(GET samples 1 second)
    list(GET samples 2 replay)
    if(NOT first STREQUAL replay OR first STREQUAL second)
      message(FATAL_ERROR "Seed variation or replay failed")
    endif()
    foreach(arg IN ITEMS seed+ seed+-0 seed+17x seed+2147483648 rand+reset+3)
      execute_process(COMMAND "${dir}/probe" "+verilator+${arg}" TIMEOUT 120
        RESULT_VARIABLE result ERROR_VARIABLE diagnostic OUTPUT_VARIABLE output)
      if(NOT result STREQUAL "1" OR NOT diagnostic MATCHES "VSIM_RESET_ARGUMENT" OR NOT output STREQUAL "")
        message(FATAL_ERROR "Invalid reset option accepted or simulated ${arg}")
      endif()
    endforeach()
    execute_process(COMMAND "${CXX}" -std=c++20 -O3 -pthread "-I${RUNTIME}"
      "${CMAKE_CURRENT_LIST_DIR}/csharp_reset_oracle.cpp" -o "${dir}/oracle"
      TIMEOUT 360 COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${dir}/oracle" TIMEOUT 120 COMMAND_ERROR_IS_FATAL ANY)
  elseif(probe STREQUAL "pure")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PURE_CONSTRAINT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Pure dispatch failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "externals")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "EXTERNAL_MEMBERS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "External definition failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "forkstate")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FORK_RNG_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Forked process identity or seed mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "detached")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "DEFERRED_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Detached weighted branch mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "process")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PROCESS_DONE" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Process identity, stream replay or shallow copy failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "procfinal")
    if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_PROCESS_CONTEXT .*csharp_procfinal.sv:9:" OR NOT out STREQUAL "")
      message(FATAL_ERROR "Inactive process handle accepted or misreported ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "bits")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "BITS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Bit predicate failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "methods")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "METHODS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Scoped methods or implicit draw failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "graphstate")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "GRAPH_STATE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Joint graph state failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "soft")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SOFT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Soft priority or frozen value failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "each")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "EACH_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Whole-sequence draws failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "rows")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ROWS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Dynamic row identity failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "mixedgraph")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MIXED_GRAPH_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Nested interval distribution or rollback mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "powers")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "POWER_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Bounded power or inverse mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "chain")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CHAIN_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Ordered draw or frozen field mismatch ${rc} ${out} ${err}")
    endif()
    execute_process(COMMAND "${CXX}" -std=c++20 -O3 -pthread "-I${dir}" "-I${RUNTIME}"
      "${CMAKE_CURRENT_LIST_DIR}/csharp_chain_oracle.cpp" -o "${dir}/oracle"
      TIMEOUT 360 COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${dir}/oracle" TIMEOUT 120 COMMAND_ERROR_IS_FATAL ANY)
  elseif(probe STREQUAL "members")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MEMBER_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Aggregate storage or member distribution mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "wholeunique")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "UNIQUE_ARRAY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Enum permutation, inheritance or rollback mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "objectarray")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "OBJECT_ARRAY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Strict handle chain, aliasing or frozen anchor mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "queuebounds")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "QUEUE_BOUNDS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Live queue predicate mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "shiftlimit")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SHIFT_LIMIT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Guarded shift limit mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "objectpins")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "OBJECT_PINS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Object pin priority mismatch ${rc} ${out} ${err}")
    endif()
    execute_process(COMMAND "${CXX}" -std=c++20 -O3 -pthread "-I${dir}" "-I${RUNTIME}"
      "${CMAKE_CURRENT_LIST_DIR}/csharp_pins_oracle.cpp" -o "${dir}/oracle"
      TIMEOUT 360 COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${dir}/oracle" TIMEOUT 120 COMMAND_ERROR_IS_FATAL ANY)
  elseif(probe STREQUAL "previous")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PREVIOUS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Previous index mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "contractclass")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CONTRACT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Class signature mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "badcycle")
    # The formerly unsupported full-width input now succeeds. Its
    # original testbench deliberately stops on successful randomize().
    if(NOT rc STREQUAL "1" OR NOT "${out}${err}" MATCHES "csharp_badcycle.sv:8: Verilog [$]stop")
      message(FATAL_ERROR "Original full cycle did not reach stop ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "widecycle")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WIDE_CYCLE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Large cycle failure ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "reductions")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FOLD_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Packed reduction failure ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "dispatch")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "DISPATCH_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected dispatch result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "family")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FAMILY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected family result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "structvalue")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "STRUCT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected structvalue result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "childcycle")
    if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED RAND_CHILD_CYCLE .*csharp_childcycle.sv:6 f_child" OR NOT out STREQUAL "")
      message(FATAL_ERROR "Unreported object cycle ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "distguard")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "GUARD_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected guard result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "disttables")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TABLES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected table result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "equalchoice")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "UNION_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected equality choice result ${rc} ${out} ${err}")
    endif()
    # Independently enumerate legal tuples on small signed domains.
    get_filename_component(src "${HOST}" DIRECTORY)
    execute_process(COMMAND "${CXX}" -std=c++20 -O3 -pthread "-I${RUNTIME}"
      "${src}/csharp_equal_oracle.cpp" -o "${dir}/oracle" TIMEOUT 360 COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${dir}/oracle" OUTPUT_VARIABLE summary
      OUTPUT_STRIP_TRAILING_WHITESPACE TIMEOUT 120 COMMAND_ERROR_IS_FATAL ANY)
    if(NOT summary STREQUAL "legal=2913 empty=462")
      message(FATAL_ERROR "Unexpected equality support ${summary}")
    endif()
  elseif(probe STREQUAL "frontfix")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FRONTFIX_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect frontfix result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "backfix")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "BACKFIX_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect backfix result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "tailseq")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TAIL_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected tail return ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "systemc")
    # The library prints its version first, on one of the two streams.
    string(REGEX REPLACE ".*\n" "" out "${out}")
    string(REGEX REPLACE "^.*SystemC [0-9].*RESERVED[ \n]*" "" err "${err}")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SYSTEMC_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect SystemC module ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "idlepins")
    if(NOT rc STREQUAL "0" OR NOT out MATCHES "^IDLE_PINS " OR NOT err STREQUAL "")
      message(FATAL_ERROR "A clocked process missed a changed input ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "void _clocked1[(]")
      message(FATAL_ERROR "Small models do not leave out clocked processes on request")
    endif()
  elseif(probe STREQUAL "savedmodel")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SAVEDMODEL_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A restored model went another way ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "rootaccess")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ROOTACCESS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect access by name or input release ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "vpiobjects")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "VPIOBJECTS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect VPI object behaviour ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "wavecontrol")
    if(NOT rc STREQUAL "0" OR NOT out MATCHES "^WAVECONTROL_OK [0-9]+$" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A waveform missed a change ${rc} ${out} ${err}")
    endif()
  elseif(probe MATCHES "^(vpilate|vpimemory)$")
    string(TOUPPER "${probe}_OK" expected)
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "A late VPI callback or write went wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "Recalculates only logic whose inputs changed")
      message(FATAL_ERROR "A model with VPI recalculates all of its logic")
    endif()
  elseif(probe STREQUAL "timeprint")
    string(CONCAT expected "Time scale of t is 1us / 1ns\n2500 12345678901234567890000 12000\n"
      "60.000000 -3.0 1000000000000000000000\n-3.00\n2500.0ns 12345678901234567890000.0ns 12000.0ns\n2500.0ns\n1.235000")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect time or real text ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "publicflat")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FLAT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected VPI result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "defaultformals")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "DEFAULT_FORMALS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect default arguments ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "staticlocals")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "STATIC_LOCALS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect static locals ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "calleffects")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CALLEFFECTS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect calls with side effects ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "classconstants")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CLASS_CONSTANTS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect constants of local classes ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "localqueries")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "LOCAL_QUERIES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect queries of locals in constant functions ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "discardedrecursion")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "DISCARDED_RECURSION_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect discarded recursive calls ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "recordarrays")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "RECORD_ARRAYS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect arrays inside structures as arguments ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "objectarrays")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "OBJECT_ARRAYS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect arrays of objects ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "packedproperties")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PACKED_PROPERTIES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect packed arrays of objects ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "instancefields")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "INSTANCE_FIELDS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect arrays inside structures of instances ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "selffeeding")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SELF_FEEDING_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect assignments that read what they drive ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "typedkeys")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TYPED_KEYS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect array patterns or structure comparison ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "vectorbounds")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "VECTOR_BOUNDS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect vector bounds ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "startupedge")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "STARTUP_EDGE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect clock edges or case at time zero ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "runseed")
    set(samples "")
    foreach(seed IN ITEMS 1 2 1)
      execute_process(COMMAND "${dir}/probe" "+verilator+seed+${seed}" RESULT_VARIABLE result OUTPUT_VARIABLE drawn
        ERROR_VARIABLE diagnostic TIMEOUT 120 OUTPUT_STRIP_TRAILING_WHITESPACE)
      string(REPEAT " ([0-9a-f]+)" 5 numbers)
      if(NOT result STREQUAL "0" OR NOT diagnostic STREQUAL "" OR NOT drawn MATCHES "^RUNSEED ${seed}:${numbers} 1$")
        message(FATAL_ERROR "Seed ${seed} failed ${result} ${drawn} ${diagnostic}")
      endif()
      list(APPEND samples "${CMAKE_MATCH_1};${CMAKE_MATCH_2};${CMAKE_MATCH_3};${CMAKE_MATCH_4};${CMAKE_MATCH_5}")
    endforeach()
    # Each of the five numbers changes with the seed and comes back with it.
    foreach(i RANGE 4)
      math(EXPR j "${i} + 5")
      math(EXPR k "${i} + 10")
      list(GET samples ${i} first)
      list(GET samples ${j} second)
      list(GET samples ${k} replay)
      if(NOT first STREQUAL replay OR first STREQUAL second)
        message(FATAL_ERROR "Number ${i} ignores the seed or doesn't repeat: ${samples}")
      endif()
    endforeach()
  elseif(probe STREQUAL "startuplogic")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "STARTUP_LOGIC_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect edges of logic at time zero ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "widewaits")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WIDEWAITS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A wide value was lost across a wait ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "enumargs")
    if(NOT rc STREQUAL "0" OR NOT out MATCHES "^ENUMARGS_OK [0-9]+$" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A label of an enumeration is missing ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "fourarrays")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FOURARRAYS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A whole array lost x or z ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "fourcalls")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FOURCALLS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong four-state subroutine, system function or assertion ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "forceargs")
    string(CONCAT expected
      "56 000abcdef0123456789abcdef 56 1 39\n"
      "56\n"
      "07 000abcdef0123456789abcdef 08\n"
      "cc 1 1c\n"
      "04\n"
      "07\n"
      "0a\n"
      "0d\n"
      "0d")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "A force lost the value of an argument ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "checkedlogic")
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "Recalculates only logic whose inputs changed")
      message(FATAL_ERROR "Logic that asserts or calls C code recalculates everything")
    endif()
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "unit 1 saw dead0001\n300 cycles, 0 wrong, 5077dcb3 85c1ce38" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong logic that asserts or calls C code ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "queuegrowth")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "QUEUE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected queue growth result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "rowstate")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ROW_STATE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected mixed row/state draw ${rc} ${out} ${err}")
    endif()
    execute_process(COMMAND "${CXX}" -std=c++20 -O3 -pthread "-I${dir}" "-I${RUNTIME}"
      "${CMAKE_CURRENT_LIST_DIR}/csharp_rowstate_oracle.cpp" -o "${dir}/oracle"
      TIMEOUT 360 COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${dir}/oracle" TIMEOUT 120 COMMAND_ERROR_IS_FATAL ANY)
  elseif(probe STREQUAL "rowsize")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ROW_SIZE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected row length result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "livestate")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "LIVE_STATE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected recursive receiver result ${rc} ${out} ${err}")
    endif()
    execute_process(COMMAND "${CXX}" -std=c++20 -O3 -pthread "-I${dir}" "-I${RUNTIME}"
      "${CMAKE_CURRENT_LIST_DIR}/csharp_livestate_oracle.cpp" -o "${dir}/oracle"
      TIMEOUT 360 COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${dir}/oracle" TIMEOUT 120 COMMAND_ERROR_IS_FATAL ANY)
  elseif(probe STREQUAL "wildkeys")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WILDCARD_KEYS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect wildkeys result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "enummap")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ENUM_MAP_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect enummap result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "recordmap")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "RECORD_MAP_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect recordmap result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "widemapops")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WIDE_MAP_OPS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect widemapops result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "overlay")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SPARSE_OVERLAY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect sparse overlay result ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/overlay.mem" overlay)
    if(NOT overlay STREQUAL "15\nc1\n@10\n55\n@20\n73\n")
      message(FATAL_ERROR "Incorrect sparse memory image ${overlay}")
    endif()
  elseif(probe STREQUAL "shrink")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SHRINK_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect foreach shrink result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "paircall")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PAIR_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect paircall result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "portslice")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PORT_SLICE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect portslice result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "rowslice")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ROW_SLICE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect rowslice result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "typechain")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TYPE_CHAIN_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect typechain result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "returnstorage")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "RETURN_STORAGE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect returnstorage result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "looplifetime")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "LOOP_LIFETIME_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect looplifetime result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "arrayinitcall")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ARRAY_INIT_CALL_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect arrayinitcall result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "mapinitcall")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MAP_INIT_CALL_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect mapinitcall result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "recordfind")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "RECORD_FIND_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect recordfind result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "objectkey")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "OBJECT_KEY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect objectkey result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "textfold")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TEXT_FOLD_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect textfold result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "sequenceset")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SEQUENCE_SET_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect sequenceset result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "callset")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CALL_SET_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect callset result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "handlefind")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "HANDLE_FIND_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect handlefind result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "projectfold")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PROJECT_FOLD_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect projectfold result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "queryinit")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "QUERY_INIT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect queryinit result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "textlocator")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TEXT_LOCATOR_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect textlocator result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "enumbits")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ENUM_BITS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect enumbits result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "enummapfmt")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ENUM_MAP_FMT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect enummapfmt result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "sparsecursor")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SPARSE_CURSOR_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect sparsecursor result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "sparsequery")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SPARSE_QUERY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect sparsequery result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "fmtzero")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "literal=< >/<> nul=< >\ndynamic=<> param=<>\nbits=< A B>/<A B>/<   A B>\nzero=<    >/<>/<      >\nformatted=< A B>/<A B>/<   A B>\nshort=< A B>/< A B  >/<   A B>\ninner=<A B>/<A B>/<A B>\ndyn=<  z>/<z  >\nend=<A   >/<A   >\nwide=< A BCDEFGH>/<A BCDEFGH>\nlive=<    >/< >\nlivefmt=< >" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect fmtzero result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "textwidth")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TEXT_WIDTH_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect textwidth result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "widestringcast")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WIDE_STRING_CAST_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect widestringcast result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "atomsign")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ATOM_SIGN_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect atomsign result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "byteliteral")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "BYTE_LITERAL_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect byteliteral result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "sparseseek")
    # The two failed value reads on line 26 must warn without inserting.
    # Successful accesses and cursor probes must remain silent.
    set(missing "%Warning-VSIM_ASSOC_MISSING: ${source}:26: owner=3 cell=1\n%Warning-VSIM_ASSOC_MISSING: ${source}:26: owner=0 cell=7\n")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SPARSE_SEEK_OK" OR NOT err STREQUAL missing)
      message(FATAL_ERROR "Incorrect sparseseek result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "constformat")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CONST_FORMAT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect constformat result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "sparserows")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SPARSE_ROWS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect sparserows result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "classmatrix")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CLASS_MATRIX_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect classmatrix result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "constrecord")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CONST_RECORD_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect constrecord result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "consttext")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CONST_TEXT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect consttext result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "constaxes")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FOREACH_CONST_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect constaxes result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "foreachflow")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FOREACH_FLOW_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect foreachflow result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "memberaxis")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MEMBER_AXIS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect memberaxis result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "mixedforeach")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MIXED_FOREACH_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect mixedforeach result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "externdefault")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "EXTERN_DEFAULT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect externdefault result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "typednew")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TYPED_NEW_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect typednew result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "pkgextern")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PACKAGE_EXTERN_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect pkgextern result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "unitimports")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "UNIT_IMPORT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect unitimports result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "wordkey")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WORD_KEY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect wordkey result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "externfactory")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "EXTERN_FACTORY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect externfactory result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "externtype")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "EXTERN_TYPE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect externtype result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "externmethod")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "EXTERN_METHOD_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect externmethod result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "inheritedtype")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "INHERITED_TYPE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect inheritedtype result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "methodexit")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "METHOD_EXIT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect methodexit result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "methodfork")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "METHOD_FORK_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect methodfork result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "forwardstatic")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FORWARD_STATIC_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect forwardstatic result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "arraydrive")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ARRAY_DRIVE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect arraydrive result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "appliedbase")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "APPLIED_BASE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect appliedbase result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "nestedbase")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "NESTED_BASE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect nestedbase result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "puredispatch")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PURE_DISPATCH_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect puredispatch result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "qualifiedports")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "QUALIFIED_PORTS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect qualifiedports result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "classreach")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CLASS_REACH_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect classreach result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "scopemap")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SCOPE_MAP_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect scopemap result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "aliaskey")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ALIAS_KEY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect aliaskey result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "mixed")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MIXED_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect mixed result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "formalbase")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FORMAL_BASE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect formalbase result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "classpair")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CLASS_PAIR_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect classpair result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "classpattern")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CLASS_PATTERN_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect classpattern result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "classforward")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CLASS_FORWARD_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect classforward result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "classconst")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CLASS_CONSTANTS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect classconst result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "factory")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SCOPED_FACTORY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect factory result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "enumdraw")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ENUMDRAW_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect enumdraw result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "genbank")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "GENBANK_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect genbank result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "rootscope")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ROOTSCOPE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect rootscope result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "wordinit")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WORDINIT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect wordinit result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "paramslice")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PARAMSLICE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect paramslice result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "instanceparts")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "INSTANCEPARTS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect instanceparts result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "modulelanes")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MODULELANES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect modulelanes result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "ifacelanes")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "IFACELANES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect ifacelanes result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "ifacesplit")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "IFACELANES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect ifacesplit result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "modportalias")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MODPORTALIAS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect modportalias result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "foreverexit")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FOREVEREXIT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect foreverexit result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "enumpattern")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ENUMPATTERN_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect enumpattern result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "queueinput")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "QUEUEINPUT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect queueinput result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "enumpath")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ENUMPATH_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect enumpath result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "enumframe")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ENUMFRAME_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect enumframe result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "enumorder")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ENUMORDER_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect enumorder result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "enumlabel")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ENUMLABEL_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect enumlabel result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "enumkey")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ENUMKEY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect enumkey result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "keycasts")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "KEYCASTS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect keycasts result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "keyparam")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "KEYPARAM_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect keyparam result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "forwardtype")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FORWARDTYPE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect forwardtype result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "concreteclasses")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CONCRETE_CLASSES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect concreteclasses result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "qualifiedstatic")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "QUALIFIED_STATIC_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect qualifiedstatic result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "staticowner")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "STATIC_OWNER_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect staticowner result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "classconfig")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CLASS_CONFIG_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect classconfig result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "classactuals")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CLASS_ACTUALS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect classactuals result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "schema")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CLASS_SCHEMA_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect schema result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "placement")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ARRAY_PLACEMENT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect placement result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "typekeys")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TYPE_KEYS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect typekeys result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "ifacebits")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "INTERFACE_BITS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect ifacebits result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "recordinit")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "RECORD_INIT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect recordinit result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "packedrecord")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PACKED_RECORD_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect packedrecord result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "recordslice")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "RECORD_SLICE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect recordslice result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "ifacescope")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "IFACE_SCOPE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect ifacescope result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "ifaceview")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "IFACE_VIEW_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect ifaceview result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "recordarray")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "RECORD_ARRAY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect recordarray result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "delayedif")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "DELAYED_IF_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect delayedif result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "castmask")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CAST_MASK_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect castmask result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "inheritedif")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "INHERITED_IF_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect inheritedif result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "rowbind")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ROW_BIND_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect rowbind result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "iftype")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "IF_TYPE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect iftype result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "aliasreturn")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ALIAS_RETURN_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect aliasreturn result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "typedparams")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TYPED_PARAMS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect typedparams result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "arrayslots")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ARRAY_SLOTS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect arrayslots result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "staticrows")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "STATIC_ROWS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect staticrows result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "packedclock")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PACKED_CLOCK_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect packedclock result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "packedfields")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PACKED_FIELDS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect packedfields result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "fixedpatterns")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FIXED_PATTERNS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect fixedpatterns result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "eighttargets")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "EIGHT_TARGETS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect eighttargets result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "recordqueue")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "RECORD_QUEUE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect recordqueue result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "fixedrows")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FIXED_ROWS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect fixedrows result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "arrayfold")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ARRAY_FOLD_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect arrayfold result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "realloc")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "REALLOC_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect realloc result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "rowvalues")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ROW_VALUES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect rowvalues result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "aliasrows")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ALIAS_ROWS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect aliasrows result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "tuplemap")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TUPLE_MAP_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect tuplemap result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "rowshapes")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ROW_SHAPES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect rowshapes result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "livequery")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "LIVE_QUERY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect livequery result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "liverows")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SEQUENCE_ROWS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect liverows result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "slices")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "QUEUE_SLICES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect slices result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "enumlanes")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PACKED_ENUM_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect enumlanes result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "enumdependency")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ENUM_DEPENDENCY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect enumdependency result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "bounded")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "BOUNDED_BEHAVIOR_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect bounded result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "nullcast")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "NULL_CAST_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect discarded cast or null result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "badcasttask")
    if(NOT rc STREQUAL "1" OR NOT out STREQUAL "TASK_RETAINED" OR
        NOT err MATCHES "^VSIM_CAST_FAILED [^\n]*csharp_badcasttask.sv:15 incompatible cast source[\r\n]*$")
      message(FATAL_ERROR "Incorrect task cast failure or store ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "locator")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "LOCATOR_RESULTS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect locator result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "castdomains")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CAST_DOMAINS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect castdomains result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "rekey")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "INDEX_COPY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect rekey result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "handlemap")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "HANDLE_MAP_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect handlemap result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "nestedif")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "NESTED_IF_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect nested interface alias ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "labels")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "LABELS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect array enumerator values ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "hierarray")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "HIER_ARRAY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect hierarchical array access ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "ifshape")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SHAPE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect interface array position ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "generic")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "GENERIC_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect generic interface binding ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "projection")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PROJECTION_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect array projection or string index ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "poscopy")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "POSITIONAL_COPY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect positional port or array copy ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "fixedinit")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FIXED_INIT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect declaration order or initializer ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "mapalias")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MAP_ALIAS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Map alias, default or replacement mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "typedmap")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TYPED_MAP_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Incorrect map identity, tuple or index side effect ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "aliasstate")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "NESTED_STATE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected alias or state binding ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "rowrecursion")
    if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED RAND_GRAPH_RECURSION .*csharp_rowrecursion.sv:5 f_child" OR NOT out STREQUAL "")
      message(FATAL_ERROR "Unreported recursive graph ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "ragged")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ROWS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected row result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "stream")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "STREAM_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected random stream result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "grid")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "GRID_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected grid result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "packedset")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PACKED_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected packedset result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "rowdomain")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ROWS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected rowdomain result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "guardtree")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "GUARDS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected guardtree result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "elementorder")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ORDER_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected elementorder result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "tuples")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TUPLES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected tuples result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "shapes")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SHAPES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected shapes result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "wordbudget")
    if(NOT rc STREQUAL "1" OR NOT err MATCHES "VSIM_UNSUPPORTED .*csharp_wordbudget.sv:10 RAND_WORD_SEARCH: budget exhausted" OR NOT out STREQUAL "")
      message(FATAL_ERROR "Unexpected search limit result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "wordcast")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CAST_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected wordcast result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "words")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WORDS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected words result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "retained")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "RETAINED_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected retained result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "protected")
    file(READ "${dir}/Vt.h" header)
    if(header MATCHES "demo-key|OpaqueFrame|private_data|low_marker|high_marker|local_packet|csharp_protected")
      message(FATAL_ERROR "Protected model exposed an identifier")
    endif()
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR
       NOT out MATCHES "^%Warning-UNSATCONSTR: (PS[A-Za-z0-9]+):4: Unsatisfied constraint")
      message(FATAL_ERROR "Missing protected conflict: ${rc} ${out} ${err}")
    endif()
    set(file_id "${CMAKE_MATCH_1}")
    set(expected "%Warning-UNSATCONSTR: ${file_id}:4: Unsatisfied constraint\n%Warning-UNSATCONSTR: ${file_id}:5: Unsatisfied constraint\nPROJECTION_OK")
    if(NOT out STREQUAL expected)
      message(FATAL_ERROR "Unexpected protected diagnostic: ${out}")
    endif()
    execute_process(COMMAND "${dir}/probe" "+verilator+wno+unsatconstr+1" TIMEOUT 120
      RESULT_VARIABLE quiet_rc OUTPUT_VARIABLE quiet ERROR_VARIABLE quiet_err OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT quiet_rc STREQUAL "0" OR NOT quiet STREQUAL "PROJECTION_OK" OR NOT quiet_err STREQUAL "")
      message(FATAL_ERROR "Protected quiet mode failed")
    endif()
  elseif(probe STREQUAL "columns")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "COLUMNS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unexpected columns result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "guardedpin")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "GUARDED_PIN_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Guarded pin or live queue mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "sharedmode")
    set(expected "%Warning-UNSATCONSTR: ${source}:6: Unsatisfied constraint: 'static constraint shared_rule { y==5; }'\n%Warning-UNSATCONSTR: ${source}:7: Unsatisfied constraint: 'constraint instance_rule { y==9; }'\nSHARED_MODE_OK")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Shared mode or partial activation mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "modes")
    # The simulator prints UNSATCONSTR on stdout. Check the two complete
    # source predicates in order, followed by exactly one success marker.
    set(expected "%Warning-UNSATCONSTR: ${source}:5: Unsatisfied constraint: 'constraint low { x==12; }'\n%Warning-UNSATCONSTR: ${source}:6: Unsatisfied constraint: 'constraint high { x==31; }'\nMODE_OK")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong active rules or conflicts ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "cyclic")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CYCLIC_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Cyclic draw mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "nested")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "NESTED_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Nested randomization failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "callbacks")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CALLBACK_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong hook dispatch or typed bound ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "sequence")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SEQUENCE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Sequence projections failed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "ordered")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ORDERED_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Ordered distribution failure ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "generalsched")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "GENERAL_SCHED_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "General scheduler fallback mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "settleloop")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SETTLE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Combinational loop settled to a wrong value ${rc} ${out} ${err}")
    endif()
    # A default that a pass overwrites must not cost another pass, for arrays too.
    file(READ "${dir}/Vt.h" model)
    string(REGEX MATCH "for \\(int _it = 0[^\n]*\n *_chg[0-9]* = false" flagged "${model}")
    if(NOT flagged STREQUAL "")
      message(FATAL_ERROR "A small array's settle loop counts every write as a change")
    endif()
  elseif(probe STREQUAL "looppasses")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "LOOPPASSES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A settle loop skipped something that had changed ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "for [(]int _it = 0; _run" OR model MATCHES "_chg[0-9]+ = true")
      message(FATAL_ERROR "A settle loop runs everything in each pass")
    endif()
  elseif(probe STREQUAL "consttables")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TABLES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A constant table or power of two has a wrong value ${rc} ${out} ${err}")
    endif()
    # A lookup must not build the whole table first.
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "wide_const<2048, " OR model MATCHES "Wide<2048>::fromw" OR model MATCHES "vsim_pow<(4|32|64), (3|7|8)>")
      message(FATAL_ERROR "A constant table or power of two is calculated each time")
    endif()
  elseif(probe STREQUAL "consttableonly")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ONLY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A lone constant table has a wrong value ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "sharedcopies")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SHARED_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A copied signal lost its value or type ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "foldedwires")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FOLDED_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A folded wire has a wrong value ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(model MATCHES "_gone_" OR NOT model MATCHES "_twice = ")
      message(FATAL_ERROR "Wires that are read once were not folded, or others were")
    endif()
  elseif(probe STREQUAL "onlychanged")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CHANGED 7e6fcdd8" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Logic missed a changed value ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "Recalculates only logic whose inputs changed")
      message(FATAL_ERROR "A name turned the skipping of unchanged logic off")
    endif()
  elseif(probe STREQUAL "localwires")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "LOCAL_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A local wire or a latch has a wrong value ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "\n    uint8_t [a-z0-9]*_lw_sum = 0;" OR model MATCHES "\n  uint8_t [a-z0-9]*_lw_sum = 0;")
      message(FATAL_ERROR "A wire of one block is not a local variable")
    endif()
  elseif(probe STREQUAL "buspieces")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PIECES c23dbaf8" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A piece of a bus reached its reader too late ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(model MATCHES "for \\(int _it = 0")
      message(FATAL_ERROR "Pieces of a bus that don't overlap count as a loop")
    endif()
  elseif(probe STREQUAL "splitbus")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SPLITBUS fee91069" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A piece of a split bus was lost ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "_bank_sel_31 = 0" OR model MATCHES "_bank_sel = 0" OR NOT model MATCHES "_entry_in_83{}")
      message(FATAL_ERROR "A bus that is only used in fixed pieces keeps one variable")
    endif()
    if(NOT model MATCHES "_up = 0" OR model MATCHES "_piece\\(")
      message(FATAL_ERROR "A bus that is also read across its pieces must stay whole")
    endif()
  elseif(probe STREQUAL "wholebits")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WHOLEBITS 55e92bee 110" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A whole vector gets something else than bit by bit ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(model MATCHES "infos__en" OR NOT model MATCHES "shared__en")
      message(FATAL_ERROR "Only a net with two drivers needs to know which bits float")
    endif()
    if(NOT model MATCHES "= vsim_bits_back\\(")
      message(FATAL_ERROR "A loop that turns a vector around still moves single bits")
    endif()
  elseif(probe STREQUAL "trackedasserts")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "0: 1204 685
1: 1441 446
2: 1625 263
3: 1499 391
4: 1097 792
5: 1028 861
6: 1009 879
7: 1782 107
8: 1757 131
9: 1554 334
10: 1885 0
11: 1205 684
12: 1487 229
13: 1710 0
14: 238 1651
15: 1651 237
16: 1192 641
17: 1203 623
18: 1038 852
19: 1118 607
20: 1498 199
236")
      message(FATAL_ERROR "Sequences of fixed length count something else ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "_sva16.open" OR model MATCHES "_sva17.open")
      message(FATAL_ERROR "Attempts must be bits of a word if, and only if, one is long enough")
    endif()
  elseif(probe MATCHES "^clocking(drives|parts)$")
    file(READ "${CMAKE_CURRENT_LIST_DIR}/csharp_${probe}.txt" expected)
    string(STRIP "${expected}" expected)
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL expected)
      message(FATAL_ERROR "Clocking outputs or their parts ${rc} ${out} ${err}")
    endif()
  elseif(probe MATCHES "^(rowinitials|rowstarts|elementrepeats|mapcopies|rowparts|fieldstreams|sequencevalues|interfacecounters|constructordefaults|clockingorder|outsideindexes|outsideindexes_4state|tolerances|netdrivers_4state|changewaits_4state|plaintypes_4state|forces_4state|files_4state|blockarrays|argumentcopies|arrayarguments_4state|arrayresults|assertions_4state|timeformats|timeformats_4state|arrayresults_4state|mixeddrivers_4state)$")
    file(READ "${CMAKE_CURRENT_LIST_DIR}/csharp_${probe}.txt" expected)
    string(STRIP "${expected}" expected)
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL expected)
      message(FATAL_ERROR "Values differ from csharp_${probe}.txt ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "implicitlists")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "IMPLICITLISTS_OK")
      message(FATAL_ERROR "An implicit event list misses changes ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "clockingsteps")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "7 posedge
7 sync.a=1 sync.b=1 c=1
7 b=0
7 x=1
7 posedge
7 sync.a=0 sync.b=1 c=0
7 sync.y=1
7 b=1
7 x=0
9 z=1
17 posedge
17 sync.a=1 sync.b=1 c=1
17 sync.y=0
17 b=0
17 x=1
17 posedge
17 sync.a=0 sync.b=1 c=0
17 sync.y=1
17 b=1
17 x=0
19 z=0
27 posedge
27 sync.a=1 sync.b=1 c=1
27 sync.y=0
27 b=0
27 x=1
27 posedge
27 sync.a=0 sync.b=1 c=0
27 sync.y=1
27 b=1
27 x=0
29 z=1
37 d=0 e=0 f=0
39 d=1 e=1 f=0 g=0 v=0000
44 d=1 e=1 f=0 g=0 v=0000
47 d=1 e=1 f=1
49 d=0 e=0 f=1 g=1 v=0100
54 d=0 e=0 f=1 g=1 v=0100
57 d=0 e=0 f=1
59 d=1 e=1 f=1 g=0 v=1100
64 d=1 e=1 f=1 g=0 v=1100
67 d=1 e=1 f=0
69 d=0 e=0 f=0 g=1 v=1101
74 d=0 e=0 f=0 g=1 v=1101")
      message(FATAL_ERROR "A clocking block took its samples, woke its processes or drove its outputs in the wrong region ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "vifclocking")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "5 mon0 d=0 now 1
7 mon1 d=0 now 10
15 mon0 d=1 now 2
21 mon1 d=10 now 20
25 mon0 d=2 now 3
35 mon1 d=20 now 30
'{'hf, 'h1, 'h2, 'h3} '{'h0, 'h10, 'h2, 'h3}
'{'{'h0, 'h0, 'hf}, '{'h0, 'h0, 'h0}} '{'{'h0, 'h0, 'h0}, '{'h0, 'h0, 'h10}}
'{'hf, 'h1, 'h2, 'h3} '{'h4d, 'h10, 'h63, 'h3} 99 3
'{'h4d, 'h10, 'h63, 'h3} 1
bus,bus1 4 1")
      message(FATAL_ERROR "A virtual interface used the clocking block or arrays of another instance ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "signedparts")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "parts 01f0 f9f9 f80
conditions 0 1 0 0 0 0
select 0003 shift 0002
functions 5 8 0 ff
stores 000fff80 000fff80
case 0
wide ffff8ffff8ffff8ffff8 ffffffffffffffffe0
again again 8f")
      message(FATAL_ERROR "A signed operand lost its sign in an expression with a size of its own ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "intresults")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "counts 1 1 1 1
sizes 1 1 1 1
less 1 1 1 1
status 1 1 1 1
extended 0001, unsigned 1")
      message(FATAL_ERROR "A result of type int was compared as an unsigned value ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "defaultparts")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "3939 3939 9393 33
ffff 44 93939999
993939 5a5a")
      message(FATAL_ERROR "A default value did not reach every element of an array ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "portnumbers")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "0 00000000 00000000 00
'{'h7, 'h8, 'h9, 'ha} '{'{'h7, 'h8}, '{'h9, 'ha}}
1 10213243 113264a7 56
'{'he, 'hf, 'h10, 'h11} '{'{'he, 'hf}, '{'h10, 'h11}}
2 1728394a 184079c3 5f
'{'h15, 'h16, 'h17, 'h18} '{'{'h15, 'h16}, '{'h17, 'h18}}
3 1e2f4051 1f4e8edf 44
'{'h1c, 'h1d, 'h1e, 'h1f} '{'{'h1c, 'h1d}, '{'h1e, 'h1f}}
4 25364758 265ca3fb 4d
'{'h23, 'h24, 'h25, 'h26} '{'{'h23, 'h24}, '{'h25, 'h26}}
5 2c3d4e5f 2d6ab817 4a")
      message(FATAL_ERROR "An element of an array read through a port was out of date ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "onesigned")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "wires 00ff 01fe 007f 00ffffffff 101
text 255 4294967295 255 4294967295 2361183241434822606846 252 255
call 00ff, cast 00ff, signed -1
arrays -1 -1 1 xy")
      message(FATAL_ERROR "A concatenation of one signed value was taken as signed ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "doublewidth")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "000000000000000000085a123456789abcdef1
000000000000000000085a123456789abcdef1
fffffffffffffffffff85a123456789abcdef1
85a123456789abcdef185a123456789abcdef1
0000000000000000000 0000000000000000001
0000000000000000000 0000000000000000001
00000000000000000010000000000000000001")
      message(FATAL_ERROR "A port of twice the width of its value was filled wrongly ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "buspatterns")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "163 163
163 163 175, ff01
075 163, 163 163
163 163, 163 163, 3501
58d63 00c03, 163 075")
      message(FATAL_ERROR "A pattern written to an element of an interface lost the type of its items ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "consttypes")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "0007fff9 0007fff9 00000033 00000003 fffffffa 003f1299 e0 0e fffffff9
0007fff9 0007fff9 00000033 00000003 fffffffa 003f1299 e0 0e fffffff9
fff9 fff9 fff9 fff9 ffff 8
fff9 fff9 fff9 ffff ffff fff9 00f9 0009")
      message(FATAL_ERROR "A constant function lost the size or sign of an array of a named type ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "constranges")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "03bbc37d ad234533 fedc56ec 1255a7ab5c 00055bff
03bbc37d ad234533 fedc56ec 1255a7ab5c 00055bff
00002233 00002233 00003456 00000034 00002233 00002233 00002233 00002233 00001122 00003344 0000abcd 000000cd 00005678 00000007 0000009a
2233 2233 3456 2233 2233 2233 1122 3344 abcd 5678
56 56 5678 5678 6
36fc11c3 36fc11c3
22 2 3 9")
      message(FATAL_ERROR "A constant function used the wrong bits for a range of an outer dimension ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "constpatterns")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "91066a57 9cea33672fe13880 00c8a4 00000576 33073308
91066a57 9cea33672fe13880 00c8a4 00000576 33073308
1234 12a3 0534 1634 3434 09ff 2807 8324 00000010 00033422 00000090 00000013
1234 12a3 0534 1634 3434 09ff 2807 8324 00000010 00033422 00000090 00000013
010000000e930000004d 01000000004d0000009a 03000000004d000004d0 01000000000dfffffff8
00000000000000c974 00000000000001404d 00000000000000004d 00000000000000000d 00009a00000000004c
010000000e930000004d 01000000004d0000009a 03000000004d000004d0 01000000000dfffffff8
00000000000000c974 00000000000001404d 00000000000000004d 00000000000000000d 00009a00000000004c")
      message(FATAL_ERROR "A constant function read an assignment pattern wrongly ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "constsizes")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "a1 00000000000040000000000 040000000000
a2 0000000000000fffffffff2 00fffffffff2
a3 000000000000000001fff20 0000001fff20
a4 000000000000000001fff20 00001fff20
a5 0000000000000003f200000 003f200000
a6 0000000000000001e400000 001e400000
a8 000000000000000000fffe4 00000fffe4
a9 3c000000000000000003ff8 3c000000000000000003ff8
b1 000000000001efffffffff3 1efffffffff3
b2 0000000000000fffffffff2 fffffffff2
b3 000000000000000000ffffe 00000ffffe
b5 0000000000000ffffffffe4 ffffffffe4
b6 00000000000000000000009 00000009
a1 1 1
a2 3 3
a3 3 3
a4 2 2
a5 2 2
a9 22 22
b1 6 6
d
1 2 1 2")
      message(FATAL_ERROR "A constant function gave a value the wrong size before storing or comparing it ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "enumsigns")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "1 ffff
2 ffff
3 ffff
4 ffff
5 ffff
6 ffff
7 ff9c
8 000c
9 ffff
10 ffff
11 00ff
12 fffe
13 ffff
14 fffe
15 ffff
16 ffff
17 ffff
18 ffff
19 ffff
20 ffff
21 ffff
22 fffe
23 ffff
24 ffff
25 ffff
26 ffff
27 ffff
28 00ff
29 fffe
30 ffff
31 ffff
32 00ff
33 000f
34 ffff
35 fffc
36 fffc
37 ffff
38 ffff
39 ffff
40 ffff
41 ffff
42 ffff
43 ffff
44 ffff
45 1 1 1 1
46 -1 -1 -1 -1 -1
47 ffff
48 00ff
49 000f
50 000f
51 0001
1 1 1
1 1 1
00 0 0 0")
      message(FATAL_ERROR "An element or member of a signed named type lost its sign ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "selfsized")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "0000000000000000000000007
000000000000000fffffffffd
0000000fffffffffffffffffd
0000000fffffffffffffffffe
0000000007
007 007 007 007 03f 000
3 007 3 007 ab
'{'h6, 'h4} 007 1
ok
7
0000000000000000000000000ffffffff0000000000000000000000005
3fffffff0000000000000000000000005 0000000000000000000000005 fffff
000000040000000000000000000000005
ffffca 000018 000018 ffff03 000001")
      message(FATAL_ERROR "An expression in braces took the size of its surroundings or lost a sign ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "laterdefault")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "'{'h0, 'h0, 'h0, 'h0} '{'h0, 'h0, 'h0} '{'h0, 'h0, 'h0, 'h0, 'h0, 'h0, 'h0, 'h0} '{'{'h0, 'h0, 'h0}, '{'h0, 'h0, 'h0}}
'{'h0, 'h0, 'h0, 'h0} '{'h0, 'h0, 'h0} '{'h0, 'h0, 'h0, 'h0, 'h0, 'h0, 'h0, 'h0} '{'{'h0, 'h0, 'h0}, '{'h0, 'h0, 'h0}}
'{'h1, 'h1, 'h1, 'h1} '{'h5, 'h5, 'h5} '{'h1, 'h1, 'h1, 'h1, 'h1, 'h1, 'h1, 'h1} '{'{'h1, 'h1, 'h1}, '{'h1, 'h1, 'h1}}
'{'h2, 'h2, 'h2, 'h2} '{'h55, 'h55, 'h55} '{'h2, 'h2, 'h2, 'h2, 'h2, 'h2, 'h2, 'h2} '{'{'h2, 'h2, 'h2}, '{'h2, 'h2, 'h2}}
'{'h4, 'h4, 'h4, 'h4} '{'h550, 'h550, 'h550} '{'h4, 'h4, 'h4, 'h4, 'h9, 'h4, 'h4, 'h4} '{'{'h4, 'h4, 'h4}, '{'h4, 'h4, 'h4}}")
      message(FATAL_ERROR "A nonblocking default pattern was stored at once ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "genvarsigns")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "0000 1111 0000 fffffffd ffffffff
3 -1 1 0000000000000003
1 0 1 0000000000000001
-1 0 1 ffffffffffffffff")
      message(FATAL_ERROR "A genvar was read as unsigned ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "importedtop")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "a 1
2 5 6 20")
      message(FATAL_ERROR "An import at the top of a file was not seen ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "arraywaits")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "2 2 2
3 3 2
4 4 3
7654 12
b2a1")
      message(FATAL_ERROR "A block missed a change of an array of an interface, or a stream was reordered wrongly ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "calledparts")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "0003 11 0 0
0006 11 0 0
000d 00 0 0
001a 11 1 1
0035 00 3 3
006b 11 6 6
00d6 11 d d
01ac 00 a a
0358 11 5 5
06b0 11 b b
0d60 00 6 6
1ac1 11 c c
3583 11 8 8
6b06 11 0 0
d60d 11 0 0
ac1b 11 1 1")
      message(FATAL_ERROR "A block with a function call missed a change of a variable that it writes itself ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "constupdates")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "a 0000000000000000001a 0000000000000000001a
b 000000000021ffff00c8 000000000021ffff00c8
c 00000000000096003200 00000000000096003200
d 00000000000000552ecd 00000000000000552ecd
e 00000000000000aafff0 00000000000000aafff0
1 0 1 1 00000000000000000017 000000000000007f0001 00000000000000000003
1 0 1 1 00000000000000000017 000000000000007f0001 00000000000000000003")
      message(FATAL_ERROR "A compound assignment in a constant function used the wrong size or sign ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "instanceslices")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "000a2ef29 926c26326 0ab455eab fc9fc9fc9
000823aaa 726726326 caa454daa a12a13a13")
      message(FATAL_ERROR "An expression was divided wrongly between instances ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "busarrays")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "1 2 3 4, 00000 00000, 0000000000000000000000002 0000000000000000000000001, 00f
9 3 7 a 6 5
2 3, 00000 00000, 00f 010
5 6
1 53 3 4, 00000 35800, 00000001a8000000000000002 0000000000000000000000001, 140
9 3 7 a 6 5
53 54, 35800 36800, 140 073
5 6
1 53 198 4, c6800 35800, 0000000630000000000000002 0000000000000000000000001, 20c
9 c 7 9 6 6
53 54, 35800 36800, 20c 05d
6 7")
      message(FATAL_ERROR "A module did not write an array of an interface through its port ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "portpatterns")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "3c008 0180f 00000 00802
07 08 03
07 01 09 09
0701 0109
ffff 000f 0001
0000100000000000000000001 0000100000000000000000001
1.0 1.5 ab x 3 3
-1 5 -1 5
3c00f 3c00f
01 01 07
01 ffff
ffff 0001 0000
0000000000000000000000707 fffffffffffffffffffffffff 0.5 q -1 7 4
3c009 0181f 00000 01802
85 86 07
85 03 1b 1b
8503 0309
0002 0002 0003
0000300000000000000000001 0000300000000000000000001
3.0 1.5 cd x 3 3
2 5 2 5
3c01d 3c01d
03 03 85
01 ffff
0002 0001 0000
0000000000000000000008585 0000000000000000000000002 0.5 q 2 -123 9")
      message(FATAL_ERROR "A pattern on an array port lost the type of its elements ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "partpatterns")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "0701 0109
0501 0109
0701 0109
0701 0109
0101 0707
01c80f 004809
0107
1 0007 0007
2 0102 0102
3 0707 0101
4 0707 0003
5 ff ff
6 01 01
7 000801 000801
8 004809 01c83f
9 0707
10 0101
11 0007 0007 0701 0701
13 000005 000005
14 002805
15 ffff")
      message(FATAL_ERROR "An item of a pattern lost the width of its part ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "callorder")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "concatenation: 1 2 
wide concatenation: 1 2 3 
three wide parts: 1 2 3 
stream from the right: 1 2 
stream from the left: 1 2 
two targets: 1 2 
packed structure: 1 2 3 
named fields: 2 3 1 
operators: 1 2 3 
array element: 2 1 
added to an element: 1 2 
nonblocking: 2 1 
two indices: 3 1 2 
bit: 2 1 
part: 2 1 
two elements: 3 4 1 2 
1 2 3
arguments: 1 2 3 
1 0000000000000000000000002 3
wide arguments: 1 2 3 
element '{'h0, 'h7, 'h0, 'h0, 'h0, 'h0, 'h0, 'h0}
bit 00000000000000000000000000000010
part 00000092
wide part 0000000000000000000000090
queue '{'h0, 'h7, 'h0, 'h0}
associative '{'h1:'h7}
two dimensions '{'{'h0, 'h0, 'h0, 'h0}, '{'h0, 'h7, 'h0, 'h0}, '{'h0, 'h0, 'h0, 'h0}, '{'h0, 'h0, 'h0, 'h0}}
field 00000700
real 0.000000 1.500000
character aQcd
nonblocking '{'h0, 'h3, 'h0, 'h0, 'h0, 'h0, 'h0, 'h0}
two targets '{'h0, 'h3, 'h3, 'h0, 'h0, 'h0, 'h0, 'h0} 4
index first '{'h0, 'h3, 'h3, 'h0, 'h0, 'h6, 'h0, 'h0} 5
object '{'h0, 'h5, 'h0, 'h0} 1 0
dynamic array 0 3")
      message(FATAL_ERROR "Functions ran in another order or a store used an old index ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "partlist")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "all: 0000 1, 03 03 03 02 12, 34 30
x: 0000 1, 03 03 03 02 12, 34 30
a: 1010 1, 03 03 03 02 12, 34 30
x: 1010 1, 03 03 03 02 12, 34 30
n: 1010 1, 03 03 03 02 12, 34 30
w: 1010 1, 03 03 03 02 12, 34 30
v: 1010 7, 03 03 03 02 12, 34 30
mem[1]: 1010 7, 03 63 03 02 12, 34 30
i: 1010 7, 06 06 06 03 12, 34 30
s.g: 1010 7, 06 06 06 03 17, 34 30
bus[3]: 1010 7, 06 06 06 03 17, 3c 30
w: 1010 7, 06 06 06 03 17, 3c 30
bus[0]: 1010 7, 06 06 06 03 17, 3d 36")
      message(FATAL_ERROR "A block must run only when its event list changes ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "checksthathold")
    set(expected "925d5f25950fb744abcad99534814717")
    string(MD5 lines "${out}")
    if(NOT rc STREQUAL "0" OR NOT lines STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Assertions report something else ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    string(REGEX MATCHALL "sva::Prop _sva[0-9]+" checks "${model}")
    list(LENGTH checks checks)
    string(REGEX MATCHALL "_only_x[^a-z]" mentions "${model}")
    list(LENGTH mentions mentions)
    if(NOT checks EQUAL 9 OR mentions GREATER 1)
      message(FATAL_ERROR "Assertions that can't fail are still checked: ${checks} assertions, ${mentions} mentions of what only they read")
    endif()
  elseif(probe STREQUAL "vacuouspass")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "default: 4/0 4/0 4/0 3/0 2/0 0/4 4/0 4/0 4/0 4/0 4/0 4/0 0/4 4/0 4/0 0/4 0/4 cover 0 4 0
vacuous off: 0/0 0/0 0/0 0/0 0/0 0/4 0/0 0/0 0/0 0/0 0/0 4/0 0/4 0/0 0/0 0/4 0/4 cover 0 4 0
pass on: 4/0 4/0 4/0 4/0 4/0 0/4 4/0 4/0 4/0 4/0 4/0 4/0 0/4 4/0 4/0 0/4 0/4 cover 0 4 0
pass off: 0/0 0/0 0/0 0/0 0/0 0/4 0/0 0/0 0/0 0/0 0/0 0/0 0/4 0/0 0/0 0/4 0/4 cover 0 4 0
nonvacuous on: 0/0 0/0 0/0 0/0 0/0 0/4 0/0 0/0 0/0 0/0 0/0 4/0 0/4 0/0 0/0 0/4 0/4 cover 0 4 0
disabled: 4/0 4/0 4/0 4/0 4/0 0/4 0/0 4/0 4/0 0/4 4/0 4/0 0/4 4/0 4/0 0/4 0/4 cover 0 4 0
matched: 4/0 3/0 3/0 4/0 4/0 0/4 4/0 4/0 4/0 4/0 4/0 4/0 4/0 4/0 4/0 0/4 0/4 cover 4 4 3
off: 0/0 0/0 0/0 0/0 0/0 0/0 0/0 0/0 0/0 0/0 0/0 0/0 0/0 0/0 0/0 0/0 0/0 cover 0 0 0")
      message(FATAL_ERROR "Implications without a match have another result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "vacuousnested")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "0: 10 0
1: 10 0
2: 9 0
3: 10 0
4: 0 10
5: 0 0")
      message(FATAL_ERROR "Implications without a match have another result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "boolasserts")
    if(NOT rc STREQUAL "0" OR NOT err STREQUAL "" OR NOT out STREQUAL "0: 1653 237
1: 1643 246
2: 1622 268
3: 1395 208
4: 1448 213
5: 1690 199
6: 1411 478
7: 1437 452
8: 1564 326
9: 1203 687
10: 1643 246
11: 1395 208")
      message(FATAL_ERROR "A Boolean property counts something else ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "splitflow")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SPLITFLOW 869d9764" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A divided always block computes something else ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(model MATCHES "for \\(int _it = 0")
      message(FATAL_ERROR "Statements that don't depend on each other still form a loop")
    endif()
  elseif(probe STREQUAL "splitblocks")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SPLIT c7fc9e44" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A split statement lost an assignment ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    # The settled logic is written a second time for the case that everything has to run.
    string(FIND "${model}" "void _settle_plain0(" again)
    string(SUBSTRING "${model}" 0 ${again} model)
    string(REGEX MATCHALL "for \\(int _it = 0" loops "${model}")
    list(LENGTH loops loops)
    if(NOT loops EQUAL 1)
      message(FATAL_ERROR "Expected only the loop that can't be split, not ${loops}")
    endif()
  elseif(probe STREQUAL "splitkeeps")
    string(CONCAT expected
      "three 1\n"
      "note 1\n"
      "1: 00 10 00 00 1\n"
      "2: 10 00 00 00 1\n"
      "three 3\n"
      "three 3\n"
      "3: 10 10 11 10 1\n"
      "4: 11 00 00 01 1\n"
      "three 5\n"
      "note 5\n"
      "note 5\n"
      "5: 00 11 00 11 5\n"
      "6: 00 01 00 00 5\n"
      "three 7\n"
      "three 7\n"
      "7: 00 11 11 10 5\n"
      "8: 00 11 01 01 5\n"
      "three 9\n"
      "note 9\n"
      "9: 00 10 00 00 9\n"
      "10: 00 00 01 00 9\n"
      "three 11\n"
      "three 11\n"
      "11: 00 10 11 10 9\n"
      "12: 11 11 01 01 9\n"
      "three 13\n"
      "note 13\n"
      "note 13\n"
      "13: 11 11 00 11 13\n"
      "14: 11 01 01 00 13\n"
      "KEEPS_OK\n"
      "three 15\n"
      "three 15\n")
    string(FIND "${out}\n" "${expected}" at)
    string(REGEX MATCHALL "unique case, but multiple matches found" reports "${out}${err}")
    list(LENGTH reports reports)
    if(rc STREQUAL "0" OR NOT at EQUAL 0 OR NOT reports EQUAL 1)
      message(FATAL_ERROR "A print, task call or violation was lost or repeated ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "countedloops")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "LOOPS 2a20f7ed" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A loop over an array computed something else ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    foreach(form IN ITEMS "NbaCopy<uint16_t, 64, true> " "NbaCopy<uint32_t, 5, false> " "NbaQueue<0xfffULL> " "_sum[0-9]+ [+]= " "[.]put[(]")
      if(NOT model MATCHES "${form}")
        message(FATAL_ERROR "An array loop is no longer generated as a plain one: ${form}")
      endif()
    endforeach()
  elseif(probe STREQUAL "widework")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WIDE 45c2a37f" OR NOT err STREQUAL "")
      message(FATAL_ERROR "An operation on a wide vector or a loop over fields computed something else ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(model MATCHES "__AVX2__|_mm256" OR NOT model MATCHES "int32_t _i[0-9]+ = 0; _i[0-9]+ <= 3;")
      message(FATAL_ERROR "Wide vectors use x86 instructions, or a loop over fields is no longer a plain one")
    endif()
  elseif(probe STREQUAL "copyread")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "self 7 1
self 8 7 seen 3
child 8
self 9 8 seen 4
child 9
self 10 9 seen 5
child 9" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A copy showed a value too early ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "plainstarts")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "co_return; co_await 'x' \"co_return;\"\nPLAIN_OK 8 2" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Initial blocks without waits mismatch ${rc} ${out} ${err}")
    endif()
    file(STRINGS "${dir}/Vt.h" built REGEX "void _coro_init_[0-9]+[(]")
    list(LENGTH built count)
    if(count LESS 11)
      message(FATAL_ERROR "Initial blocks without waits are still coroutines")
    endif()
  elseif(probe STREQUAL "splitfold")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SPLITFOLD 35cb2f12" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Divided block with folded wires mismatch ${rc} ${out} ${err}")
    endif()
    file(STRINGS "${dir}/Vt.h" built REGEX "s[0-9]+_kind = ")
    if(built)
      message(FATAL_ERROR "A folded wire that a divided block reads got its storage back")
    endif()
  elseif(probe STREQUAL "manylevels")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "0 0\nMANYLEVELS 0 86 200" OR NOT err STREQUAL "")
      message(FATAL_ERROR "First levels of many clocks mismatch ${rc} ${out} ${err}")
    endif()
    file(STRINGS "${dir}/Vt.h" built REGEX "void _first_levels0_[0-9]+[(]")
    list(LENGTH built count)
    if(count LESS 2)
      message(FATAL_ERROR "One function reads the first level of every clock")
    endif()
  elseif(probe STREQUAL "widejoin")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WIDEJOIN_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Long concatenation mismatch ${rc} ${out} ${err}")
    endif()
    file(STRINGS "${dir}/Vt.h" built REGEX "WideJoin<(1200|1792|1620)>[(][)][.]")
    list(LENGTH built count)
    if(count LESS 3)
      message(FATAL_ERROR "Long concatenations are copied for every part")
    endif()
  elseif(probe STREQUAL "deepnest")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "DEEPNEST_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Deeply nested code mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "manyprocesses")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MANYPROCESSES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Processes in several functions mismatch ${rc} ${out} ${err}")
    endif()
    # One function with all of the calls, or all of the names, takes minutes to compile in a large design.
    file(STRINGS "${dir}/Vt.h" divided REGEX "void (_calls0_1|_register_names1)[(]")
    list(LENGTH divided count)
    if(NOT count EQUAL 2)
      message(FATAL_ERROR "Calls and names of a large design were not divided: ${divided}")
    endif()
  elseif(probe STREQUAL "portrace")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "1 1, before 0 0
2 2, before 1 1
3 3, before 2 2
4 4, before 3 3
PORTS 4" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A port showed a value too early, or a stored string woke nothing ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "delayedassigns")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "short pulse: 1 changes 0
early: 1
in time: 0 changes 1
early: f
in time: 6
0a 030b | 0d 030b | 0d 030d kept 020b
0c 030d | 0f 030d | 0f 030f kept 030d
0e 030f | 11 030f | 11 0311 kept 030f
10 0311 | 13 0311 | 13 0313 kept 0311
12 0413 | 15 0413 | 15 0415 kept 0313
14 0415 | 17 0415 | 17 0417 kept 0415" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A delayed assignment came at the wrong time or woke nothing ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "Recalculates only logic whose inputs changed")
      message(FATAL_ERROR "Delayed assignments make all logic run after each change")
    endif()
  elseif(probe STREQUAL "tiedoff")
    file(READ "${dir}/Vt.h" model)
    string(REGEX MATCHALL "uint8_t prev_e0_[0-9]+" clocks "${model}")
    list(LENGTH clocks clocks)
    if(NOT clocks EQUAL 2 OR model MATCHES "prev_c0_1" OR model MATCHES "dead_[a-z]+[)]")
      message(FATAL_ERROR "Logic that can never change is still in the model: ${clocks} clocks")
    endif()
    # The expected output is Verilator's.
    file(READ "${CMAKE_CURRENT_LIST_DIR}/csharp_tiedoff.txt" expected)
    string(STRIP "${expected}" expected)
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Logic behind a constant went wrong ${rc} ${out} ${err}")
    endif()
  elseif(probe MATCHES "^(tiedasserts|tiedforce|tiedwrites|tiedexport)$")
    # The expected output is Verilator's.
    file(READ "${CMAKE_CURRENT_LIST_DIR}/csharp_${probe}.txt" expected)
    string(STRIP "${expected}" expected)
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "A signal that other code changes was taken for a constant ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(probe STREQUAL "tiedwrites" AND model MATCHES "s[0-9]+_really_off[)]")
      message(FATAL_ERROR "The probe found no constant, so it proves nothing")
    endif()
    if(probe STREQUAL "tiedasserts")
      string(REGEX MATCHALL "if [(][(]static_cast<uint64_t>[(]s[0-9]+_dead_en[)]" enables "${model}")
      list(REMOVE_DUPLICATES enables) # A group repeats the code of its processes
      list(LENGTH enables enables)
      if(NOT enables EQUAL 1)
        message(FATAL_ERROR "Assertions kept logic that can never run: ${enables} processes")
      endif()
    endif()
  elseif(probe MATCHES "^(tiedvpi|tiedroot|tiedsaved|tied_4state|startclock_4state)$")
    string(TOUPPER "${probe}_OK" expected)
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "A program found a constant where a signal can change or is unknown ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if((probe STREQUAL "tiedvpi" AND model MATCHES "s[0-9]+_hidden[)]") OR (probe STREQUAL "tiedsaved" AND model MATCHES "uint64_t prev_e0 "))
      message(FATAL_ERROR "The probe found no constant, so it proves nothing")
    endif()
  elseif(probe STREQUAL "tiedtrace")
    file(READ "${probe_work}/tiedtrace.vcd" wave)
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TIEDTRACE_OK" OR NOT err STREQUAL "" OR
       NOT wave MATCHES " en " OR NOT wave MATCHES " gated " OR NOT wave MATCHES "b10100101 " OR NOT wave MATCHES "b1010 ")
      message(FATAL_ERROR "Constants are missing from the waveform ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "clockedges")
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "_look_at_edges")
      message(FATAL_ERROR "Every clock is read in each round")
    endif()
    # The expected output is Verilator's.
    file(READ "${CMAKE_CURRENT_LIST_DIR}/csharp_clockedges.txt" expected)
    string(STRIP "${expected}" expected)
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "A process missed an edge ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "earlywrites")
    file(READ "${dir}/Vt.h" model)
    string(REGEX MATCHALL "_changed \\|= t[0-9]+" early "${model}")
    list(LENGTH early early)
    if(early GREATER 3)
      message(FATAL_ERROR "${early} clocked processes wake readers before the commit")
    endif()
    # The expected output is Verilator's.
    file(READ "${CMAKE_CURRENT_LIST_DIR}/csharp_earlywrites.txt" expected)
    string(STRIP "${expected}" expected)
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "The reader of a value ran too late ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "changewatch")
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "_look_at_watches")
      message(FATAL_ERROR "Every latch compares its inputs in each round")
    endif()
    # The expected output is Verilator's.
    file(READ "${CMAKE_CURRENT_LIST_DIR}/csharp_changewatch.txt" expected)
    string(STRIP "${expected}" expected)
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "A latch missed a change of its inputs ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "elementparts")
    # The expected output is Verilator's.
    file(READ "${CMAKE_CURRENT_LIST_DIR}/csharp_elementparts.txt" expected)
    string(STRIP "${expected}" expected)
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "A nonblocking write to part of an array element was lost ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "delayedclock")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "10: 02 02 03 02 01
20: 04 04 05 07 02
30: 06 06 07 04 07
40: 08 08 09 0d 04
50: 0a 0a 0b 0e 0d
60: 0c 0c 0d 0b 0e
70: 0e 0e 0f 08 0b
80: 10 10 11 19 08" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A delayed assignment came at the wrong time or woke nothing ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "Recalculates only logic whose inputs changed")
      message(FATAL_ERROR "Delayed assignments make all logic run after each change")
    endif()
  elseif(probe STREQUAL "quietclock")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "at 15: 0 1
done at 100: a 24 late 84
slow 105: a 24 b 31 c 54 seen 21 11
edge 115: a 27 swap 50 61
after 120: a 30 swap 61 77
done at 270: a 75 late 900
done at 420: a 120 late 2340
done at 590: a 171 late 4788
end 716: 210 2530 29507 207 3571 3677 7038 d024adaa" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A clock or a register moved out of turn ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "_clock_[0-9]+_wait\\(\\);")
      message(FATAL_ERROR "A clock runs as a process")
    endif()
    if(model MATCHES "unread = static_cast")
      message(FATAL_ERROR "Logic that nothing reads was kept")
    endif()
  elseif(probe STREQUAL "clocksteps")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "25: count is 3, late 2 copied 2
35: late edge, late 2 copied 2 count 4
45: same time as an edge, clk 1 count 4
70: both clocks 1 1
70: either, clk 0 late 0 count 7 late 5
75: either, clk 1 late 0 count 7 late 5
84: either, clk 0 late 0 count 8 late 6
85: same time as an edge, clk 1 count 8
125: same time as an edge, clk 1 count 12
165: same time as an edge, clk 1 count 16
205: same time as an edge, clk 1 count 20
245: same time as an edge, clk 1 count 24
285: same time as an edge, clk 1 count 28
325: same time as an edge, clk 1 count 32
365: same time as an edge, clk 1 count 36
395: end 40 28 39 99 85 39" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A step that moves a clock went wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "_clock_1_wait\\(\\);" OR NOT model MATCHES "clock_alone")
      message(FATAL_ERROR "A clock with a computed period runs as a process")
    endif()
  elseif(probe STREQUAL "clocknba")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "5: clk 0 count 0
5: clk 1 count 0
6: clk 1 count 1 seen 0
50: clk 0 count 5
55: clk 0 count 5
250: end 25 24 8 8" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A clock moved before its scheduled update ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "_coro_settle\\(0\\)")
      message(FATAL_ERROR "A clock that only schedules its level takes the long path")
    endif()
  elseif(probe STREQUAL "waitloops")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "15: loop 0 done, count 1
25: loop 1 done, count 2
35: loop 2 done, count 3
35: do while, count 3 zero 0
35: go seen, count 3
45: loop 3 done, count 4
55: polled, count 6
65: looper done, count 6
65: slow seen, count 6
100: loop 3 late, count 10
100: loop 0 late, count 10
100: loop 1 late, count 10
100: loop 2 late, count 10
115: end order 1234 woke 4 never 0 turns 3 looper 0 sleeper 2" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A waiting process missed its turn ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "await_loop" OR NOT model MATCHES "await_until")
      message(FATAL_ERROR "Processes are resumed only to wait again")
    endif()
  elseif(probe STREQUAL "briefsteps")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "na=197 nb=141 old=13931 both=9548 falls=141
seen=13 zero=1287 waits=1397 mix=11e10bb7 time=1975" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A step with only a clock went wrong ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "forceskip")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "forced 20 40
held 20 40 07
released 0a 14
follows 0f 1e
followed 1d 3a 1c
register f0 a5
free fe ab 0020 19
part 21 42 1f
TOTAL 877ff379" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A force, a release or a C function did not wake the logic ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "Recalculates only logic whose inputs changed")
      message(FATAL_ERROR "A force or an imported function turned the skipping of unchanged logic off")
    endif()
  elseif(probe MATCHES "^(loopvec|loopblock|looparr|loopcall|unreadvars|decided)$")
    set(expected_loopvec "ca3ec908398045f54c5cd831cedd1824")
    set(expected_loopblock "7460534eaf1ebdb124f66e1cdd07f25b")
    set(expected_looparr "b7c2a238255890aa79a4e3124be37e5f")
    set(expected_loopcall "e289ad9192e2671786d6e30863b22f6f")
    set(expected_unreadvars "c76d5e1217aeb8bfe748bfb2136514bc")
    set(expected_decided "3cd3961396dbd3ce40ff1e829402d700")
    set(expected "${expected_${probe}}")
    string(MD5 lines "${out}")
    if(NOT rc STREQUAL "0" OR NOT lines STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Logic without a real loop has wrong values ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(model MATCHES "for \\(int _it = 0")
      message(FATAL_ERROR "The model has a loop that the design does not have")
    endif()
  elseif(probe STREQUAL "wakeups")
    set(expected "fbe13c966acfa3c2296430589d207c06")
    string(MD5 lines "${out}")
    if(NOT rc STREQUAL "0" OR NOT lines STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "A process read logic that it had not settled ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "g_active_vproc\\) return _settle")
      message(FATAL_ERROR "A process that reads logic recalculates everything")
    endif()
  elseif(probe STREQUAL "forcewake")
    set(expected "2f86c28b1286d07fee8f5c33f61eedd1")
    string(MD5 lines "${out}")
    if(NOT rc STREQUAL "0" OR NOT lines STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "A force or a release did not reach the logic around it ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "_force_set = false;\n *_live_moved = false;\n *_moved")
      message(FATAL_ERROR "A force recalculates everything")
    endif()
  elseif(probe STREQUAL "forcecopies")
    set(expected "6a62e807d432e467a08df40b3986126c")
    string(MD5 lines "${out}")
    if(NOT rc STREQUAL "0" OR NOT lines STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "A forced clock, a forced port or its neighbors are wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "const uint8_t c6 = " OR model MATCHES "const uint8_t c7 = ")
      message(FATAL_ERROR "Copies of clocks are tested apart, or a forced one is not")
    endif()
  elseif(probe STREQUAL "bigregs")
    set(expected "0a13b9ebf3068373f75175ea20996562")
    string(MD5 lines "${out}")
    if(NOT rc STREQUAL "0" OR NOT lines STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "A commit of many registers is wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "mark_changed<true>")
      message(FATAL_ERROR "A commit copies all registers")
    endif()
  elseif(probe STREQUAL "quietstores")
    set(expected "70430d1293de056e3b8e890e61ee8c56")
    string(MD5 lines "${out}")
    if(NOT rc STREQUAL "0" OR NOT lines STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Stores to wide memory, or a process that calls C code, did not wake their readers ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    string(REGEX MATCHALL "_changed .= t[0-9]" early "${model}")
    list(LENGTH early early)
    if(NOT early EQUAL 1)
      message(FATAL_ERROR "Scheduled stores to wide memory wake their readers before the commit")
    endif()
    if(model MATCHES "TOUCH_ANY\\) _moved .= 0xffffffffffffffffULL")
      message(FATAL_ERROR "A process that calls C code wakes all logic each time it runs")
    endif()
  elseif(probe STREQUAL "samestore")
    set(expected "15ebf9168c11da76e69919720b3491a8")
    string(MD5 lines "${out}")
    if(NOT rc STREQUAL "0" OR NOT lines STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "A store to an array did not wake its readers ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "stores_change")
      message(FATAL_ERROR "Storing the same value again wakes the readers")
    endif()
  elseif(probe STREQUAL "forcefields")
    set(expected "018360fe0979e5c4703125fc25b99f6a")
    string(MD5 lines "${out}")
    if(NOT rc STREQUAL "0" OR NOT lines STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Forced bits of a wide signal are wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "hold_forced\\([^\n]*, 9\\)")
      message(FATAL_ERROR "A store to a few bits visits every forced bit")
    endif()
  elseif(probe STREQUAL "dividedbits")
    set(expected "6044eb5e4697a760f59fddb20d0a8ec1")
    string(MD5 lines "${out}")
    if(NOT rc STREQUAL "0" OR NOT lines STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "A part of an assignment is wrong ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "manyactions")
    set(expected "75 n 7, bit 7 was 0, passes 1
held 300 broken 9
1075 n 107, bit 107 was 0, passes 1
2075 n 207, bit 207 was 0, passes 1
3075 n 307, bit 7 was 1, passes 1
4075 n 407, bit 107 was 1, passes 1
5075 n 507, bit 207 was 1, passes 1
6075 n 607, bit 7 was 1, passes 1
held 300 broken 300 passes 185383 fails 617 seen 921 898")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Actions of assertions are wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "void _sva_react2\\(\\)")
      message(FATAL_ERROR "The actions of all assertions are in one function")
    endif()
  elseif(probe STREQUAL "pieceofpiece")
    set(expected "be727ef59d936e13b5182138b0bc05f6")
    string(MD5 lines "${out}")
    if(NOT rc STREQUAL "0" OR NOT lines STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Bits of a field are wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "piece_u64<528>" OR model MATCHES "extract<528>")
      message(FATAL_ERROR "A field is copied to read a few of its bits")
    endif()
  elseif(probe STREQUAL "rowbits")
    set(expected "d7c1f6b4abded592cae908902868c342")
    string(MD5 lines "${out}")
    if(NOT rc STREQUAL "0" OR NOT lines STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Bits of rows are wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(model MATCHES "for .int32_t _i[0-9]+ = (0; _i[0-9]+ <= 63|63; _i[0-9]+ >= 0);")
      message(FATAL_ERROR "A loop still copies the bits of a row one by one")
    endif()
  elseif(probe STREQUAL "heavycell")
    set(expected "2c4fb40600b675347e1b5e0a1354d378")
    string(MD5 lines "${out}")
    if(NOT rc STREQUAL "0" OR NOT lines STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Settled logic is wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "_own & 0x2ULL")
      message(FATAL_ERROR "A loop with many rounds runs together with cheap logic")
    endif()
  elseif(probe STREQUAL "farwriters")
    set(expected "7d515c66c6d3fdc0b6b61cbd8ccd01d9")
    string(MD5 lines "${out}")
    if(NOT rc STREQUAL "0" OR NOT lines STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "The parts of a structure are wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "_own & 0x20ULL")
      message(FATAL_ERROR "All logic that sets parts of one structure runs together")
    endif()
  elseif(probe STREQUAL "directregs")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "DIRECT f2a48595" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A register was stored too early ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "DirectRegs0 {" OR NOT model MATCHES "_held")
      message(FATAL_ERROR "No register was stored directly")
    endif()
  elseif(probe STREQUAL "partlyloop")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PARTLYLOOP 4fae9fa9 d9ee68d6" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A divided loop loses updates of registers that share its vectors ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "for [(]int _it = 0; _run")
      message(FATAL_ERROR "The loop beside the registers isn't divided")
    endif()
  elseif(probe STREQUAL "foldedreads")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FOLDEDREADS e6283fb4d9127dfc" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A record passed between modules is wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(model MATCHES "int _it = 0")
      message(FATAL_ERROR "A wire that is generated where it is read counts as a read of more bits than it takes")
    endif()
  elseif(probe STREQUAL "wholedefault")
    set(expected "438b0cdce0f3193e0ccf7b6f60fce4a9")
    string(MD5 lines "${out}")
    if(NOT rc STREQUAL "0" OR NOT lines STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "A default of a whole array is wrong ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "recordfields")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "RECORDFIELDS 1d213eba eb72e9b6123ddae088dae643a562ed43 e872e9b6123ddae3fffffffffffffc5d" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A record kept field by field has a wrong value ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "s[0-9]+_mixed_[0-9]+ = " OR model MATCHES "s[0-9]+_mixed = ")
      message(FATAL_ERROR "The fields of a record that only passes through must be variables of their own")
    endif()
  elseif(probe STREQUAL "errorport")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ERRORPORT 7f16af16dc54ff1532df804feb5761d4ed5316d0c2dfc648d195bf9bfb222f9a" OR NOT err STREQUAL "")
      message(FATAL_ERROR "An answer that is chosen by number is wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES " = [^\n]*vsim_pick_from\\([^\n]*, s[0-9]+_out_[0-9]+, s[0-9]+_out_[0-9]+")
      message(FATAL_ERROR "The fields of the answers must be read in place")
    endif()
  elseif(probe STREQUAL "followtests")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FOLLOWTESTS 514e234046e03400fb3200f4653ab28c" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A value that follows from others is out of date ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "_new = [^\n]*== s[0-9]+_above\\)" OR model MATCHES "_new = [^\n]*== s[0-9]+_tree\\)")
      message(FATAL_ERROR "A value that changes only with a tested one must not have a test of its own")
    endif()
  elseif(probe STREQUAL "smallfields")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SMALLFIELDS 08f4e98756c19f8fbd0ca3d4b" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A record of many small fields has a wrong value ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "Wide<99> s[0-9]+_first" OR model MATCHES "Wide<99> s[0-9]+_passed")
      message(FATAL_ERROR "A record of many small fields must stay whole only where several places use it whole")
    endif()
  elseif(probe STREQUAL "chosenfields")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CHOSENFIELDS 031ee43c22c99a92d519cb628611b0abec12b020" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A field of a record chosen at run time has a wrong value ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "vsim_pick\\(" OR model MATCHES "s[0-9]+_replies = ")
      message(FATAL_ERROR "The fields of records of which one is chosen must be variables of their own")
    endif()
  elseif(probe STREQUAL "dividedloop")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "DIVIDEDLOOP 0a8896b2" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A divided loop gets something else than a whole one ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "for [(]int _it = 0; _run" OR model MATCHES "for [(]int _it = 0; _it")
      message(FATAL_ERROR "A large loop must only run the parts whose inputs changed")
    endif()
  elseif(probe STREQUAL "sharedcode")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SHARED 66833437 b96833cb 61d5766f ed345c3c" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Instances that share their code are wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    string(REGEX MATCHALL "\n    _shared0\\(" calls "${model}")
    list(LENGTH calls calls)
    if(calls LESS 11)
      message(FATAL_ERROR "${calls} calls of the shared code")
    endif()
  elseif(probe STREQUAL "sharedruns")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "RUNS 9916470c 2648 62b06fa76cf3feb2681928cfa" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Statements that share their code are wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    string(REGEX MATCHALL "_sharedrun0\\(_at" calls "${model}")
    list(LENGTH calls calls)
    if(calls LESS 10)
      message(FATAL_ERROR "${calls} calls of the shared statements")
    endif()
  elseif(probe STREQUAL "sharedwire")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WIRE 9e203647 589a81be 8be999d8 f4f5383c" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Shared code reads an outdated wire ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    string(REGEX MATCHALL "\n    _shared0\\(" calls "${model}")
    list(LENGTH calls calls)
    if(calls LESS 11)
      message(FATAL_ERROR "${calls} calls of the shared code")
    endif()
  elseif(probe STREQUAL "startlatch")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "STARTLATCH 94667a54 a2837638 299717ee 086a4aa5" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A latch keeps the value of an initial block ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "startlatchslot")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "12 13\n12 13\n34 35\n34 35" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A latch missed what was stored before the nonblocking stores ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "portarrays")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ARRAYS 9f17c0cd b8eb 01" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Arrays that ports rename are wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    string(REGEX MATCHALL "\n  std::array<uint(16|32)_t, (64|8)> a[0-9]+_" arrays "${model}")
    list(LENGTH arrays arrays)
    if(NOT arrays EQUAL 3)
      message(FATAL_ERROR "${arrays} arrays instead of 3")
    endif()
  elseif(probe STREQUAL "bitproduct")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PRODUCTS 502d960e d08f8e70 3d6568e4 4ba6342d 336b" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Checksums with constant masks are wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    string(REGEX MATCHALL "static constexpr auto product[0-9]+_ = " tables "${model}")
    list(LENGTH tables tables)
    if(NOT tables EQUAL 10)
      message(FATAL_ERROR "${tables} tables for checksums instead of 10")
    endif()
  elseif(probe STREQUAL "startvalues")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "STARTS ffee b852 36a2 99c93ae6\nSTARTS 7afb16ff 122" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A variable misses its start value ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "startvalues_4state")
    string(CONCAT expected
      "00010100 00111100 00000101 xxxx0011 00100110 2\n"
      "01000011 11001001 xxxxxxxx xxxx0010 10000100 2\n"
      "xxxxxxxx xxxxxxxx xxxxxxxx xxxx001x 000001x0 2\n"
      "00010110 01000010 00000101 xxxx0101 00101010 2")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "A four-state variable misses its start value ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "ownvalues_4state")
    string(CONCAT expected
      "0 start 21 3f shifted 00 8a\n"
      "task 02 01\n"
      "cast fd ff 2\n"
      "00 00 00 | 01 02 03 04\n"
      "12 55 | -1 -2 -3 -3 | 7 8 | xxxx\n"
      "1 start 23 3f shifted 0b 8b\n"
      "task 03 02\n"
      "cast fd ff 2\n"
      "2 start xx xx shifted 12 88\n"
      "task 04 03\n"
      "cast fd ff 2")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "A four-state subroutine or array misses its start value ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "searchloops")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SEARCH 34f32cb8 64c552ef 20c1" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A loop that looks for the first hit is wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    string(REGEX MATCH "s[0-9]+_granted[^\n]*\\) break\\;" leaves "${model}")
    string(REGEX MATCH "s[0-9]+_get = VSIM_ONE_BRANCH" selects "${model}")
    string(REGEX MATCH "s[0-9]+_(found|each|marks)[^\n]*\\) break\\;" early "${model}")
    if(leaves STREQUAL "" OR selects STREQUAL "" OR NOT early STREQUAL "")
      message(FATAL_ERROR "Search loops aren't left at the right place: '${leaves}' '${selects}' '${early}'")
    endif()
  elseif(probe STREQUAL "partloops")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PARTS 99f7b0b4 0aa83571 cfdceb65 1533cd2e" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Loops over parts of wide vectors are wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    string(REGEX MATCHALL "VSIM_UNROLL for" unrolled "${model}")
    list(LENGTH unrolled unrolled)
    if(unrolled LESS 8)
      message(FATAL_ERROR "${unrolled} loops over parts of wide vectors are unrolled")
    endif()
  elseif(probe STREQUAL "sharedreset")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "RESET f8356106" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Registers with a shared reset are wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    string(REGEX MATCHALL "try { seq" processes "${model}")
    list(LENGTH processes processes)
    if(processes GREATER 2 OR NOT model MATCHES "mark_changed\\(static_cast")
      message(FATAL_ERROR "The reset is tested more than once, or registers are compared one by one")
    endif()
  elseif(probe STREQUAL "settleskip")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SKIP_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Logic was not settled after a change ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "arraydelay")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ARRAY_DELAY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Array net or element delay mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "finishstep")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PEER FINISH_STEP_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Finish did not end the time step cleanly mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "firstevent")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FIRST_EVENT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "First evaluation of a sensitivity list mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "recordhandle")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "RECORD_HANDLE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Class handle inside a record mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "modportexport")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MODPORT_EXPORT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Exported interface method or tristate array mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "disablegenerate")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "DISABLE_GENERATE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Disable of a block elsewhere in the design mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "dottedcalls")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "DOTTED_CALLS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Dotted function or task call mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "functask")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FUNC_TASK_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Task started by a function mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "arraylocals")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ARRAY_LOCALS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Local array initializer mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "untimedmailbox")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "UNTIMED_MAILBOX_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Mailbox without timing mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "latetarget")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "LATE_TARGET_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Target of a delayed assignment mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "unsigned")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "UNSIGNED_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Unsigned projection failure ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "forcerelease")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "FORCERELEASE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Force/release or MinTypMax mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "procassign")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PROCASSIGN_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Procedural assign or deassign mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "localarrays")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "LOCALARRAYS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Local array initial value mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "recordvalues")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "RECORDVALUES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Structure value mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "displaytext")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "DISPLAYTEXT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Display format, real member or __LINE__ mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "vifmember")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "VIFMEMBER_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Virtual interface or chandle member mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "viflogic")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "VIF_LOGIC 0" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A commit undid what logic drives in an interface ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "manyclocks")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MANY_CLOCKS a2a6c5a7 5bd2 a868 a35e bf45 3" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Registers on several clocks and resets went wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "_levels == prev_e0|_rose = _levels")
      message(FATAL_ERROR "The edges of several clocks aren't found together")
    endif()
  elseif(probe STREQUAL "wholearrays")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WHOLE_ARRAYS ca36f185 1e690be9 8f8d" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Arrays that are assigned as a whole went wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "[.]differs[(]")
      message(FATAL_ERROR "Readers of an array run again although it was assigned what it held")
    endif()
  elseif(probe STREQUAL "hiersigned")
    string(CONCAT expected "HIER_SIGNED -51 -14 32718 -100 -100 -100 156 10 -131\nHIER_SIGNED -100 -100 -300 -100 -100\n"
      "HIER_SIGNED 49 14 50 100 100 100 100 00 131\nHIER_SIGNED 100 100 300 100 100")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "A signed variable lost its sign in a hierarchical name ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "manymemories")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MANY_MEMORIES 40ba0c05 c9cd1e4f f376aa5a0c8955a5f376aa5a8" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Stores to many small memories went wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "_queued\\[1\\]" OR NOT model MATCHES "MarkedQueue<NbaW_")
      message(FATAL_ERROR "A commit looks at every memory")
    endif()
  elseif(probe STREQUAL "sinkchain")
    if(NOT rc STREQUAL "0" OR NOT out MATCHES "SINK_CHAIN 2f6f7a6f a1d2$" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A long chain of logic in front of a register went wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "_now[0-9]+_")
      message(FATAL_ERROR "Logic that only one clocked process reads is settled")
    endif()
  elseif(probe STREQUAL "hiersigned")
    string(CONCAT expected "HIER_SIGNED -51 -14 32718 -100 -100 -100 156 10 -131\nHIER_SIGNED -100 -100 -300 -100 -100\n"
      "HIER_SIGNED 49 14 50 100 100 100 100 00 131\nHIER_SIGNED 100 100 300 100 100")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "A signed variable lost its sign in a hierarchical name ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "idleorder")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "IDLE_ORDER 629e0301 000006cb0000715b" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A commit missed registers of a process that ran ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "idlereports")
    file(READ "${CMAKE_CURRENT_LIST_DIR}/csharp_idlereports.txt" expected)
    string(STRIP "${expected}" expected)
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Processes that only report went wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "void _due_again[0-9]+[(]")
      message(FATAL_ERROR "Processes that only report run at every edge")
    endif()
  elseif(probe STREQUAL "forcegroups")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "399 f39bcc6e\n799 8096c681\n1199 81f20695\nFORCE_GROUPS 31da75e2 975aa47e 1 5" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Forces, or registers that several processes share, went wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "RegisterRange _groups" OR NOT model MATCHES "bool _look_at_edges[(]")
      message(FATAL_ERROR "A force keeps all clocked processes running")
    endif()
    string(REGEX MATCHALL "VProcActiveGuard _ag[(]_always" guards "${model}")
    list(LENGTH guards guards)
    if(NOT guards EQUAL 1) # The one that draws a random number
      message(FATAL_ERROR "${guards} clocked processes set up their process")
    endif()
  elseif(probe STREQUAL "idlestart")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "IDLE_START e4d69b5d 00000011" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A register that an initial block stores to as well went wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "void _clocked1[(]")
      message(FATAL_ERROR "Initial blocks keep clocked processes running")
    endif()
  elseif(probe STREQUAL "learnedgroups")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "LEARNED_GROUPS 7864b057" OR NOT err STREQUAL "")
      message(FATAL_ERROR "The usual model is wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" usual)
    # One model learns, one uses that, and three have groups that make no sense. All have to do the same. The last file is
    # damaged, so it has to give the usual model.
    foreach(kind IN ITEMS learn use small large damaged)
      file(MAKE_DIRECTORY "${dir}/${kind}")
      if(kind STREQUAL "learn")
        set(groups --learn-groups)
      elseif(kind STREQUAL "use")
        set(groups --groups "${dir}/learned.groups")
      elseif(kind STREQUAL "small")
        set(groups --random-groups 1)
      elseif(kind STREQUAL "large")
        set(groups --random-groups 2)
      else()
        file(READ "${dir}/learned.groups" text)
        string(REPLACE "\nmodule unit_" "\nmodule unit" text "${text}")
        file(WRITE "${dir}/damaged.groups" "${text}")
        set(groups --groups "${dir}/damaged.groups")
      endif()
      execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/${kind}/Vt.h" ${groups}
        ERROR_VARIABLE said TIMEOUT 180 COMMAND_ERROR_IS_FATAL ANY)
      file(READ "${dir}/${kind}/Vt.h" model)
      if(kind STREQUAL "damaged")
        if(NOT model STREQUAL usual OR NOT said MATCHES "usual groups, because it is damaged")
          message(FATAL_ERROR "A damaged groups file changed the model: ${said}")
        endif()
        continue()
      endif()
      if(model STREQUAL usual OR (kind STREQUAL "use" AND NOT said MATCHES "learned groups, 99 of 99 pieces known"))
        message(FATAL_ERROR "The ${kind} model has the usual groups: ${said}")
      endif()
      execute_process(COMMAND "${CXX}" -std=c++20 -O0 -DVELOSIM_CHECK_SETTLE -pthread "-I${dir}/${kind}" "-I${RUNTIME}" "${HOST}" -o "${dir}/${kind}/model"
        TIMEOUT 360 COMMAND_ERROR_IS_FATAL ANY)
      execute_process(COMMAND "${CMAKE_COMMAND}" -E env "VELOSIM_GROUPS=${dir}/learned.groups" "${dir}/${kind}/model"
        RESULT_VARIABLE other_rc OUTPUT_VARIABLE other_out ERROR_VARIABLE other_err TIMEOUT 120)
      string(STRIP "${other_out}" other_out)
      if(NOT other_rc STREQUAL "0" OR NOT other_out STREQUAL "${out}" OR NOT other_err STREQUAL "")
        message(FATAL_ERROR "The ${kind} model differs: ${other_rc} ${other_out} ${other_err}")
      endif()
    endforeach()
  elseif(probe STREQUAL "latchcommit")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "LATCH_COMMIT 744aaf0867cd1eae" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A commit left out a latch that changed alone ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "mark_changed<true>")
      message(FATAL_ERROR "The commit copies all registers, so this tests nothing")
    endif()
  elseif(probe STREQUAL "idledelay")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "IDLE_DELAY b3a7d7b2 793a48cd" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A process missed the change of a wire with a delay ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "void _clocked1[(]")
      message(FATAL_ERROR "Wires with a delay keep clocked processes running")
    endif()
  elseif(probe STREQUAL "idleclocks")
    if(NOT rc STREQUAL "0" OR NOT out MATCHES "IDLE_CLOCKS 77f73bb7 07070706$" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Clocked processes that were left out went wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "void _clocked1[(]" OR model MATCHES "s[0-9]+_next_wide =")
      message(FATAL_ERROR "Clocked processes run although nothing changed, or logic that one of them reads is settled")
    endif()
  elseif(probe STREQUAL "latestores")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "LATE_STORES fd0cae2b 7e 31 later299" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Nonblocking assignments with a delay went wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "LateStores _late")
      message(FATAL_ERROR "Each delayed store starts a process")
    endif()
  elseif(probe STREQUAL "plaindelays")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PLAIN_DELAYS a1b965ab 3050 30522" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Plain delays around much logic went wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "Recalculates only logic whose inputs changed")
      message(FATAL_ERROR "Plain delays make a model run all of its logic after every change")
    endif()
  elseif(probe STREQUAL "manyparts")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MANY_PARTS 88c541e3 43baf3df34e2ca25d2923eb37d0b067fa07" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Stores to parts of many memories went wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "part[(]MarkedQueue<NbaW_")
      message(FATAL_ERROR "A commit looks at every memory")
    endif()
  elseif(probe STREQUAL "manyedges")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MANY_EDGES a6d7553e 10 5cbf" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Edges of 151 clocks and resets went wrong ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "_look_at_edges2")
      message(FATAL_ERROR "The edges of many clocks aren't found together")
    endif()
  elseif(probe STREQUAL "waitskip")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WAIT_SKIP c7964f51 113" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Logic was not settled after a step of an initial block ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "_wait_pc0" OR NOT model MATCHES "Recalculates only logic whose inputs changed")
      message(FATAL_ERROR "The compile-time schedule doesn't skip unchanged logic")
    endif()
  elseif(probe STREQUAL "idleactions")
    # Verilator's result
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "neg 3 0 0
7 3 0 5a5a 0081001b2d083dc7
57 8 6 5a61 f6d8371cb7097b89
neg 8 138 8
107 8 11 5a5c 3d5adb302badd821
157 13 145 5b5c 802066c0e2301539
neg 13 20 7
207 13 150 5b62 529750ef61c4e94a
257 18 155 5b5c e8d44c0672e7539c
neg 18 157 7
307 18 160 5b9a 479b00743ed9e919
357 123 38 5aa2 98a7ff8ff40cdc6f
neg 23 166 23" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A clocked process next to an assertion's action went wrong ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "actioncommit")
    # Verilator's result
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "neg 256
7 0 74ca47a5b95a4d84
57 5 8ebcde7057c553de
neg 264
107 10 b651b598f5c55295
157 14 3d90f9f200df970b
neg 273
207 19 7e4b6da55d350777
257 24 b82fe72651a555f8
neg 281
307 28 e2008766913ca07c
357 34 33caadd3b434518b
neg 290" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A commit left out a register that an assertion's action changed ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "mark_changed<true>")
      message(FATAL_ERROR "The commit copies all registers, so this tests nothing")
    endif()
  elseif(probe STREQUAL "twowriters")
    # Verilator's result
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TWO_WRITERS 7439b634ec2fa7fa" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A commit left out a register that a second process changed ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "mark_changed<true>")
      message(FATAL_ERROR "The commit copies all registers, so this tests nothing")
    endif()
  elseif(probe STREQUAL "startmarks")
    # The order of initial blocks is free. This is the result with all logic run after each of them.
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "6f12b834 f007c534 401cdb9b 1
914c25f3 5b478bcf" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Logic missed what an initial block stored ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "_wake_started")
      message(FATAL_ERROR "The model doesn't mark what its initial blocks store")
    endif()
  elseif(probe STREQUAL "startmany")
    # Verilator's result
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "310c01ae087299fc
START_VALUES 4f9e9929718bbf3a" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A commit or the logic left out what an initial block stored ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "mark_changed<true>" OR NOT model MATCHES "_wake_started")
      message(FATAL_ERROR "The commit copies all registers or the starts mark nothing, so this tests nothing")
    endif()
  elseif(probe STREQUAL "manyregs")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MANY_REGS 9c7e4940cab8bb5e" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A commit missed readers of changed registers ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "mark_changed")
      message(FATAL_ERROR "The registers weren't compared in blocks")
    endif()
  elseif(probe STREQUAL "paddedregs")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PADDED_REGS 0" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A commit overwrote other registers ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "outlinedregs")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "OUTLINED_REGS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Register in an outlined process mismatch ${rc} ${out} ${err}")
    endif()
    file(READ "${dir}/Vt.h" model)
    if(NOT model MATCHES "Recalculates only logic whose inputs changed")
      message(FATAL_ERROR "The design does not reach the plan for direct registers")
    endif()
  elseif(probe STREQUAL "settlereads")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SETTLE_READS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Combinational read mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "shownblocks")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "1 0 090cfa18\n2 0 7b3674cb\n3 0 fa25f492\nshown 35\nassert 35\n[35] %Error: csharp_shownblocks.sv:55: Assertion failed in top.t: unique case, but multiple matches found for '1'h1'\n4 1 2ec76662\nshown 45\nassert 45\n[45] %Error: csharp_shownblocks.sv:55: Assertion failed in top.t: unique case, but multiple matches found for '1'h1'\n5 1 56395ca6\nshown 55\nassert 55\n[55] %Error: csharp_shownblocks.sv:55: Assertion failed in top.t: unique case, but multiple matches found for '1'h1'\n6 1 b5e79db6\nshown 65\n7 1 2a2cbe16\nshown 75\n8 1 c8c40d56\nshown 85\nassert 85\n[85] %Error: csharp_shownblocks.sv:55: Assertion failed in top.t: unique case, but multiple matches found for '1'h1'\n9 1 1d5169d6\nshown 95\nassert 95\n10 1 88d797d6" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Time of a message from a combinational block mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "covergroups")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "COVERGROUPS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Coverage percentage mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "covergroupforms")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "COVERGROUP_FORMS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Coverage percentage mismatch in covergroupforms ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "crossbins")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CROSS_BINS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Coverage percentage mismatch in crossbins ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "covergroupcounts")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "COVERGROUP_COUNTS ce8933a8" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Count of a bin mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "sampledclocks")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SAMPLED_CLOCKS 450 0 321 0 150 0 149 0 150 0" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Sampled value with its own clock mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "pastinitial")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "9 9 9|9 9 9|10 9 11|11 9 11|12 10 11|0" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Value before the first tick mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "globalclock")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "GLOBAL_CLOCK 5 5 5 20 3 3" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Global clock mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "letscopes")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "LET 11 36 6 52 1002 51 135 42 52 61 3 35 8" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Name in a let mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "textcharacters")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CHARACTERS a f b 0 0 97 R q B 4 3 0110001001100001" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Character of a returned text mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "timeliterals")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TIMES 20 20.0 40 7.0 7.0 9.0 3000 20 1" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Time literal mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "forcechain")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "0 1 1 9 1 0000000000000000000000000\n5 6 6 e 2 5555555555555555555555555\n1 2 2 a 2\n7 8 2 a 2\n0 8" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Force that follows a net mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "delayedges")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "n 1 35\nk 0 41\nk 1 61\nn 2 75\nk 2 81\nk 3 101\n2 2 4" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Delay after a clock edge mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "specparams")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "0 y=0 z=0 y3=0 z3=0\n4000 y=0 z=1 y3=0 z3=1\n12000 y=1 z=1 y3=0 z3=1\n14000 y=1 z=0 y3=0 z3=0\n16000 y=1 z=0 y3=1 z3=0\n33500 y=0 z=0 y3=1 z3=0\n34000 y=0 z=1 y3=1 z3=1\n37500 y=0 z=1 y3=0 z3=1\n5 -3 2.500000 11111 4" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Specify parameter mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "nestedparams")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "705707 3533707 1008707\n1f 1ffffffff ff\nffffffffffffffffffffffff8 3ffffffffffffffff7 ffffffffffffffffffff" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Type of a nested parameterized class mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "lateclocks")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "top.t.u.a_wide 5 00000000000000000000\ntop.t.u.a_past 25 2\ntop.t.u.a_quarter 45 2 3\ntop.t.u.a_half 45 4 5\ntop.t.u.c_half 65\ntop.t.u.a_gated 75 7\ntop.t.u.a_clk.note 95 9 10\ntop.t.u.a_sum 125 9 11" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Assertion on a clock of the design mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "actionblocks")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "edge 0010 1\npast 0 0 0 0 0 1 2\nedge 0010 0\nedge 0010 0\nnext 1 2\nhalf 2 0 0 1\nproc 11 top.t.a_proc.say\nvar 42 35\npast 2 0 2 4 1 4 2\nedge 1001 0\nedge 0010 0\nhalf 2 2 1 1\nuntil 3 4\nuntil 3 4\nuntil 3 4\nuntil 3 4\nuntil 3 4\npast 4 0 4 8 3 10 2\nedge 0101 0\ncover 10\nuntil 4 5\nnow 6\nedge 0010 0\nhalf 2 4 2 1\nuntil 5 6\npast 6 0 6 12 5 40 2\nuntil 6 7\nhalf 2 6 3 1\nuntil 7 8" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Action block mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "rootnames")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "6 8 7\n21 20 8\n9 3c f 4\n6 12 5\n10 5\n11\n3 12 5\n50 7 52\n77\n21 66 66 22\n7 14\n3 bc 3\n9 4 20\n1 12\n6\nB 2 8\nzz 3 3.0\n8 10 81\n1 3\n5 6 9 \n15" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Name that starts at \$root mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "lateinstance")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "36 34 565 12 12\n0 2 92345670 f0\n900800 9 c6 11\n77 e late 2.5 4\n70 fd 3f f 36\n5 11 8 11\n11 6 1\n5" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Select in an instance that comes later mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "lateparts")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "0a 01 0 0123456789abcdef\n0a 01 1 2\n0123456789abcdef1122334455667788266e83a0ff3ac8a0 7723456789abcdef1122334455667788266e83a00a3ac8a0\n21 21 5432\n0a 04 0020\n21 21\n0000000005 0000000164 003ab23cd4" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Part of a record in an instance that comes later mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "forcepattern")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "0262b0077fffffff0000 f000000000000000000040000008000000100050887 12ffffff 100000040000000c00100000000000000000000
3c00000080000001ffff 04000000800000010007 01020304
3fffffffffffffffffff 03030303" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong widths in a forced pattern ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "autoarrays")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "11 0 0 0 q 1 1 f 16; 1 11 0 0 q 2 0 f 8; 1 0 12 0 q 3 0 f 8; 1 0 0 13 q 4 0 f 8;" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Automatic array in a block of a static module mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "realtext")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "603 000| 701  1.50| 15 -705032704 705032704 0 -3 2147483647" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Long text of a real number, or a real number that doesn't fit an integer, mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "latcharrays")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "001 080 0010000000000000000001001 0000000400000000000000000 008 001 000000000000001001
001 '{'h1, 'h0, 'h0, 'h8, 'h0, 'h0, 'h0, 'h0} '{'h1, 'hffe, 'h0, 'h0} '{'h1, 'h2, 'h3, 'hffe} '{'h1, 'h2, 'h3, 'hffe}
'{'h8, 'h9, 'ha, 'hb} 0001 '{'h8, 'h9, 'hff6, 'hff7} ff7
008 080 0080000000000000000008008 0000002000000000000000000 008 001 000000000000008008
008 '{'h1, 'h0, 'h0, 'h8, 'h0, 'h0, 'h0, 'h0} '{'h8, 'hff7, 'h0, 'hff7} '{'h8, 'h9, 'ha, 'hff7} '{'h1, 'h2, 'h3, 'hffe}
'{'h8, 'h9, 'ha, 'hb} 0001 '{'h8, 'h9, 'hff6, 'hff7} ffe
008 0b0 0080000000000000000008008 0000002000000000000000000 02b 008 000000000000008008
008 '{'h1, 'h0, 'h0, 'h8, 'h0, 'h0, 'h2b, 'h0} '{'h8, 'hff7, 'h0, 'hff7} '{'h8, 'h9, 'ha, 'hff7} '{'h8, 'h9, 'ha, 'hff7}
'{'h2b, 'h2c, 'h2d, 'h2e} 1101 '{'h2b, 'h2c, 'hfd3, 'hfd4} fdb
02b 0b0 02b000000000000000002b02b 000000ac00000000000000000 02b 008 00000000000002b02b
02b '{'h1, 'h0, 'h0, 'h8, 'h0, 'h0, 'h2b, 'h0} '{'h2b, 'hfd4, 'h0, 'hfd4} '{'h2b, 'h2c, 'h2d, 'hfd4} '{'h8, 'h9, 'ha, 'hff7}
'{'h2b, 'h2c, 'h2d, 'h2e} 1101 '{'h2b, 'h2c, 'hfd3, 'hfd4} ff8" OR NOT err STREQUAL "")
      message(FATAL_ERROR "A latch that stores into an array is late ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "sameinputs")
    file(READ "${dir}/Vt.h" model)
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "4 5 2 2" OR NOT err STREQUAL "" OR NOT model MATCHES "_seen0_0")
      message(FATAL_ERROR "A process whose inputs are the same signal mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "farindex")
    # An index far outside a variable, however wide it is, must not wrap round to one of its elements.
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "00000000 00000000 00000000 00000000 00000000 00000000\n00000000 0000000000 0000000000 00 00\n00 00 00 00\n0 0 00 00\n00 01 01 00000000\n00000000 00 0 00000002\n00000004000000030000000200000001\n00000004000000030000000200000001 07 06 fffffffffffffffffffffffff 00000004000000030000000200000001 01\n00000004 00000003 00000003 0000000002 09 06\n00000004000000050000000200000001 05" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Indices far outside a variable mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "farindex_4state")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "xxxxxxxx xxxxxxxx xxxxxxxx xx xxxxxxxx\n00000004000000030000000200000001 00000004 00000003" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Indices far outside a four-state variable mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "looplocals")
    # The loop compares what a pass leaves. Writes of a default, or to arrays of the function, don't count as changes.
    file(READ "${dir}/Vt.h" model)
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "0a 0a 00 00, 0a 0a 0b 00" OR NOT err STREQUAL "" OR
       NOT model MATCHES "_old[0-9]+ == a[0-9]+_table_" OR model MATCHES "!_chg0")
      message(FATAL_ERROR "Settle loop with arrays of a function mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "wideslices")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "'{'h2000000000000000000000000, 'h3, 'hfffffffffffffffffffffffff} '{'h2000000000000000000000000, 'h3, 'hfffffffffffffffffffffffff}\n'{'h9, 'h3, 'hfffffffffffffffffffffffff, 'ha, 'hb} '{'h3, 'h2000000000000000000000000, 'h1}\n'{'{'h0, 'h0}, '{'h0, 'h7000000000000000000000001}, '{'h0, 'h0}} '{'h503, 'h5, 'h7}\n'{'h3, 'hfffffffffffffffffffffffff, 'h3, 'hfffffffffffffffffffffffff} '{'h3, 'hfffffffffffffffffffffffff, 'h3} '{'hfffffffffffffffffffffffff, 'h3} '{'h603, 'h6, 'h7}\n1 0" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Part of an array of wide elements mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "nettypes")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "NETTYPES 03 05 aa 0102 04 ac 3.75 5 8 82 84 8002 83 2.00" OR NOT err STREQUAL "")
      message(FATAL_ERROR "User-defined net type mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "bindlist")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "1 top.bindlist.a.m1|1 top.bindlist.c.m1|2 top.bindlist.b.m2|3 top.bindlist.x.a.m3|3 top.bindlist.y.a.m3|4 top.bindlist.x.g.q.m4|4 top.bindlist.y.g.q.m4|" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Bound instance mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "pastenable")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PAST_ENABLE 684 0 60 0" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Past value mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "classcovergroups")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CLASS_COVERGROUPS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Coverage percentage mismatch in a class ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "moduleclasses")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MODULE_CLASSES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Class of a module mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "nestedprops")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "NESTED_PROPERTIES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Nested property mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "disablecurrent")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "DISABLE_CURRENT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong time to read disable iff ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "disableearly")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "DISABLE_EARLY_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong early time to read disable iff ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "changeblocks")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CHANGE_BLOCKS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Change-triggered block mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "sliceforce")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SLICE_FORCE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Live slice force mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "recordindex")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "RECORDINDEX_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Indexed structure member mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "portelements")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PORTELEMENTS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Array element through an interface port mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "rowslices")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ROWSLICES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Array slice direction mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "recordtext")
    set(expected [=[
'{p:'{a:'h5, b:'h0}, q:'{'{'{a:'h0, b:'h0}, '{a:'h0, b:'h0}}, '{'{a:'h0, b:'h1}, '{a:'h0, b:'h0}}}, w:'h12340000000000000001}
'{a:'h5, b:'h0}
00000000a
'{s:"a", p:'{'{a:'h1, b:'h1}, '{a:'h2, b:'h0}}, k:'{'h3, 'h4}, n:'{'{"b", "c"}, '{"d", "e"}}, r:1.5, v:'{'h3fffffffffffffffff, 'h2}}
'{'{a:'h1, b:'h1}, '{a:'h2, b:'h0}}
'{a:'h2, b:'h0}
'{p:'{a:'h0, b:'h0}, f:'{p:'{a:'h0, b:'h0}, q:'{'{'{a:'h0, b:'h0}, '{a:'h0, b:'h0}}, '{'{a:'h0, b:'h0}, '{a:'h0, b:'h0}}}, w:'h0}, m:'{s:"", p:'{'{a:'h0, b:'h0}, '{a:'h0, b:'h0}}, k:'{'h0, 'h0}, n:'{'{"", ""}, '{"", ""}}, r:0, v:'{'h0, 'h0}}, l:'{null, t::Leaf}, n:'{'{"", ""}, '{"", ""}}, b:'{'{null}, '{top.t.b0}}, q:'{'h7}}
RECORDTEXT_OK]=])
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Structure text or array member mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "constvectors")
    set(expected [=[
556aa556aa
0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000155aa955aa8 556aa556aa 0000000000000000000000000000000000000001400000000000000000000000000000000000000140000000000000000000000000000000000000014000000000000000000000000000000000000001555aa955aa9
1 1 5 5 01000 01000 01000 10001 11 11 01010
1 1 5 5 01000 01000 01000 10001 11 11 01010
3 2 0000001000 1110 1 1 1 1 1 1 1 1 00002000
3 2 0000001000 1110 1 1 1 1 1 1 1 1 00002000
1 1 1
000000001001010011000000101000 111 1010 11 11
000000001001010011000000101000 111 1010 11 11
1110 11
2345 8765
CONSTVECTORS_OK]=])
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong constant vector result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "vectorpatterns")
    set(expected [=[
11111111 11111111 11111111 111111111110000000010011 11111110 111111111110 11111111 ffffffff 11111111 11111111 11111111 01010101 00000000
00010001 00010010 00010010 00011111
1001 0001 1001 0001
1111111100010001 1111111111110010 11111111111111111000000000110100
0101 1010 1111 1111111111111111
00010001 1111 1000 1111
1111 1111 1111 1111 11111111
111100000000 111111110000000000001111 00100100 000000011100
sub_g3 11111111 00010001
00 00 3 4
80 87 1 7 9
03 04 04 ff
VECTORPATTERNS_OK]=])
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong vector pattern result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "ifacerecords")
    set(expected [=[
2d5 11 4 11 fffffffffff | 8844822611408 8844822611408
4 3 2 05060708 | 4 3 | 06 07 2
8844822611408 8844822611408 8844822611408 8844822611408
448d020202020 3 08 308
448d020202020 3 08 308
448d020202020 3 08 308
IFACERECORDS_OK]=])
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong interface structure result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "onebitvector")
    set(expected [=[
1 1 1 5 110 11 1
t_m1          1                   1
         1|                   1|1
1 1 1 1 1
ONEBITVECTOR_OK]=])
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong one-bit vector result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "startupwaits")
    set(expected [=[
0 0
0 0
1 1
60 locked
106 2
STARTUPWAITS_OK]=])
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong startup wait result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "upwardnames")
    set(expected [=[
055 055 077
09 03 1
15 12 18 17
7 5 7
00001005 12345678 9abcdef0
UPWARDNAMES_OK]=])
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong upward name result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "forceloops")
    set(expected [=[
1 0 00 00 03 13 14 0
2 0 01 11 00 10 03 0
3 0 02 00 03 13 16 0
4 0 03 15 04 14 0d 1
5 0 01 36 25 35 0c 1
6 0 02 00 26 36 3c 0
7 0 03 38 27 37 06 1
8 0 04 00 28 38 40 0
48 58
9 0 04 00 49 59 5b 0
10 0 07 5b 4a 5a 07 1
5a 5c 07
11 0 0a 00 5b 5a 5c 0
12 0 0d 5e 5c 5d 01 1
13 0 10 00 5d 50 52 0
14 0 10 00 13 10 12 0
15 0 01 12 00 11 01 0
16 0 01 11 00 10 31 0
17 0 02 00 03 13 24 0
FORCELOOPS_OK]=])
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong value with forces in a loop ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "partforces")
    set(expected [=[
001 0
0: 033 1
   034 1
   034 1
1: 034 1
   035 1
   035 1
2: 1ff 0
   1ff 0
   1ff 0
3: 004 0
   004 0
   005 0
4: 005 0
   005 0
   006 0
n 9
n 10
00000000000000000000000000000000000000000000001111 00001111
0000000000000000000000000000000000000000000000ff01 00000391
0000000000000000000000ff00000000000000000000000001 00004491
0000000000000000000000ff00000000000000000000100001 00004491
0000000000000000000000001ffffffffffffffffffff00000 00004491
0000000000000000000000001ffffffffffffffffff0f00000 0000445a
00000000000000000000000000000000000000000000100001 0000005a
00000000000000000000000000000000000000000000100001 ffff005a
0000000000000000000000000fffffffffffffffffffffffff ffff0f5a
00000000000000000000000010000000000000000000000000 0000f05a
00000000000000000000000000000000000000000000000000 00000000
00000000000000000000000000000000000000000000000007 00000005
00000000000000000000000000000000000000000000000007 00000006
0000000000000000000000002 00000001
0000000000000000000000004 00000002
0000000000000000000000006 000000e7
0000000000000000000000000 00000000
fffffffffffffffffffffffff ffffffff
PARTFORCES_OK]=])
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong partial force result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "widepast")
    set(expected [=[
00000000000000000000000000000000000000 00000000000000000000000000000000000000 100 0
00000000000000000000000000000000000000 00000000000000000000000000000000000000 100 0
00000000000000000000000000000000000000 00000000000000000000000000000000000000 011 0
00000000000000000000000000000000000001 00000000000000000000000000000000000000 010 149
20000000000000000000000000000000000000 00000000000000000000000000000000000000 100 149
55 moved
55 unstable
20000000000000000000000000000000000000 00000000000000000000000000000000000001 011 150
65 moved
65 unstable
3fffffffffffffffffffffffffffffffffffff 20000000000000000000000000000000000000 010 150
75 top
3ffffffffffffffffffffffffffffffffffffe 20000000000000000000000000000000000000 100 150
85 moved
85 unstable
85 top
3ffffffffffffffffffffffffffffffffffffe 3fffffffffffffffffffffffffffffffffffff 011 65
WIDEPAST_OK]=])
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong wide past value result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "longchains")
    set(expected [=[
0000 00000000000000000000008c0 60 8760 48160
1001
1101
LONGCHAINS_OK]=])
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong long chain result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "alwaysprocess")
    set(expected [=[
5 5 3
ALWAYSPROCESS_OK]=])
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong always process result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "largeloop")
    set(expected [=[
0 12131415 400
57 1a1d1c1f 400
114 46474445 400
171 eeedece3 400
228 b2b3bcbd 400
285 7a757477 400
342 2e2f2c2d 400
399 06050403 400
LARGELOOP_OK]=])
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong large loop result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "gatedclocks")
    set(expected [=[
0 1 7 76 133486
1 2 8 76 133012
2 3 9 76 133379
3 4 9 76 133142
6 75
GATEDCLOCKS_OK]=])
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong many clocks result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "longconcat")
    set(expected [=[
0 7ccf885f33e67ccf99f33e67d
LONGCONCAT_OK]=])
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong long concatenation result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "forkarrays")
    set(expected [=[
addr 00000044
5 00000100 f 0
15 00000101 f 0
25 00000102 f 1
3
addr 00000048
35 00000100 3 0
45 00000101 5 1
55 0000010a 1 0
65 00000115 2 0
75 00000120 3 1
85 00000011 1 0
85 00000011 1 0
95 0000001c 2 1
'{'h0, 'h11, 'h22, 'h33}
FORKARRAYS_OK]=])
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong forked array argument result ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "recordrows")
    set(expected [=[
3 1
10 4
7 1
8
8
5 0
'{"a", "b"}
'{'h1, 'h2, 'h0}
'{'h2, 'h1} '{'h2, 'h1}
'{arr:'{'{}, '{'{}, '{}, '{t::I, t::I}}}, d:'{'{'h1, 'h2}, '{'h3}}, q:'{}, s:'{'{}, '{"a", "b"}}, f:'{'h2, 'h1}}
1 9
10 5
9
5 2
3 5
9
RECORDROWS_OK]=])
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Nested rows of a structure member mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "streambits")
    set(expected [=[
24 32 0 99
96 96 192 64
129 32 64 3
32 24 24 258
00000007 3758096384 00000000000000000000000000000111
2000000180000000a000000540000001600000000000000000000000000000006
0200000001000000
1 0 0
1 0
0 1
STREAMBITS_OK]=])
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Size of a dynamic value or stream mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "observedclock")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "'{v:top.t.b0, w:'{null, top.t.b0}}\ntop.t.b0.who\nOBSERVEDCLOCK_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Clocking block event mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "sampledclock")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SAMPLEDCLOCK_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Sampled value mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "namedfork_sync")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "NAMEDFORK_SYNC_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Synchronous named fork or disable mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "tristate")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "TRISTATE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Tristate net mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "alias_live")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ALIAS_LIVE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Live net alias or supply net mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "priorityb")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PRIORITYB_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Priority B semantics mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "coro_fork_disable")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "CORO_FORK_DISABLE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Coroutine fork/disable/VDynScope mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "realargs")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "REALARGS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Real and integral argument conversion mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "partlydriven")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PARTLYDRIVEN_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Logic undid a scheduled update of other bits ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "processseeds")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "PROCESSSEEDS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Initial blocks draw the same random numbers ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "wildconst")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WILDCONST e1e4c9ccd6280d50" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Don't care digits of a constant were lost ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "wildrepeat")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WILDREPEAT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Don't care digits of a repeated part were lost ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "wildparts")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WILDPARTS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Don't care digits of a chosen part were lost ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "rowargs")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "ROWARGS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Fixed array row argument mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "dpimarshal")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "DPIMARSHAL_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "DPI argument marshaling mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "remotepacked")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "REMOTE_PACKED_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wrong packed element or member in another instance ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "eventvalue")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "EVENT_VALUE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Event control on an expression woke without a new value ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "exportsettle")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "EXPORT_SETTLE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Net not settled after an export wrote its driver ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "killedwait")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "KILLEDWAIT_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Killed waiters kept or live waiters lost ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "wave227_2state")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WAVE227_2STATE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wave 227 2-state probe mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "wave227_4state")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "WAVE227_4STATE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wave 227 4-state probe mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "wave230_2state")
    if(NOT rc STREQUAL "0" OR NOT "${out}" MATCHES "Time scale of (top[.])?t is 1s / 1ms" OR
       NOT "${out}" MATCHES "WAVE230_2STATE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wave 230 2-state probe mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "wave230_4state")
    if(NOT rc STREQUAL "0" OR NOT "${out}" MATCHES "Time scale of (top[.])?t is 1s / 1ms" OR
       NOT "${out}" MATCHES "wave230 4-state info" OR NOT "${out}" MATCHES "wave230 4-state warn" OR
       NOT "${out}" MATCHES "WAVE230_4STATE_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Wave 230 4-state probe mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe MATCHES "^(streamfit|textcalls|ifacehandles|ifacesched|genclass|statictask|classevents|pulls|consolidated|insidebounds_4state|xvalues_4state|casts_4state|insidewidths|insidewidths_4state|constantfill_4state|embeddedc|hiermembers|eventorder|portnets|svaforms|forcelive|cycledelays|attempts|assertcontrol|disableiff|mathformats|storedtwo_4state|elementparts_4state|strongdelays|libstrings|libclasses|libarrays|libresults|libforks|softbases|solverobjects|solverrules|solverforms|solverlists|solverelements|timedstores|callmembers|forkrefs|wholewaits|sequenceevents|ifacearguments|instancearrays|constantrecords)$")
    # These probes check themselves and print their own name.
    string(TOUPPER "${probe}_OK" expected)
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "${probe} probe mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "solverlegal")
    # One draw follows a null handle. It fails with a warning, and the simulation goes on.
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "SOLVERLEGAL_OK" OR
       NOT err MATCHES "^%Warning: [^\n]*csharp_solverlegal.sv:[0-9]+: randomize[(][)] failed: a constraint uses a null handle\n?$")
      message(FATAL_ERROR "Legal constraints mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "badmethodfork")
    # The child sees the variable as it is when the child starts.
    if(rc STREQUAL "0" OR NOT err MATCHES "csharp_badmethodfork.sv:7: Null pointer dereferenced")
      message(FATAL_ERROR "Child did not see the assignment after the fork ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "librandom")
    # An unsolvable class in a package stops the simulation only when it is drawn.
    if(rc STREQUAL "0" OR NOT out STREQUAL "LIBRANDOM_RUNS" OR
       NOT err MATCHES "%Error: randomize[(][)] of lib::hard: .*csharp_librandom.sv")
      message(FATAL_ERROR "Undrawable library class mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "mixedwrites")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MIXED_WRITES_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Blocking write cancelled a scheduled update ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "objectnba")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "OBJECT_NBA_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "An object store did not wait for the NBA region ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "modelstats")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "MODEL_STATS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Model statistics probe failed ${rc} ${out} ${err}")
    endif()
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/stats.h" --stats "${dir}/stats.txt"
      --make-json "${dir}/build.json" TIMEOUT 180 COMMAND_ERROR_IS_FATAL ANY ERROR_QUIET)
    file(READ "${dir}/stats.txt" report)
    foreach(figure "Assertions, [$]past variables +3" "Cases proven assertions +4" "known #0 delays +1"
        "known #const delays +3" "unknown #variable delays +1")
      if(NOT report MATCHES "${figure}\n")
        message(FATAL_ERROR "Statistics lack '${figure}':\n${report}")
      endif()
    endforeach()
    file(READ "${dir}/build.json" manifest)
    string(JSON version GET "${manifest}" version)
    string(JSON header GET "${manifest}" model header)
    if(NOT version EQUAL 1 OR NOT header STREQUAL "${dir}/stats.h")
      message(FATAL_ERROR "Incorrect build description:\n${manifest}")
    endif()
    # A report left by an earlier request must not be replaced.
    execute_process(COMMAND "${READER}" "${dir}/input.uhdm" "${dir}/again.h" --stats "${dir}/stats.txt"
      TIMEOUT 180 RESULT_VARIABLE stale ERROR_VARIABLE diag)
    if(NOT stale STREQUAL "5" OR NOT diag MATCHES "VSIM_OUTPUT_REQUIRES_NEW_FILE")
      message(FATAL_ERROR "Existing statistics were replaced ${stale} ${diag}")
    endif()
  elseif(probe STREQUAL "wavescope")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "a\\nb" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Waveform probe failed ${rc} ${out} ${err}")
    endif()
    file(READ "${probe_work}/wavescope.vcd" wave)
    foreach(entry "scope module u " "var wire 4 [^ ]+ x " "var wire 8 [^ ]+ word " "var real 64 [^ ]+ level "
        "rows.0. " "rows.1. " "scope [a-z]+ g " "scope [a-z]+ unnamedblk1 " " bare " "count " "r1.5 " "b0*1011010 "
        "var wire 32 [^ ]+ seen_vlCoverageUserTrace ")
      if(NOT wave MATCHES "${entry}")
        message(FATAL_ERROR "Waveform lacks '${entry}':\n${wave}")
      endif()
    endforeach()
    if(wave MATCHES "outside|module v |genblk")
      message(FATAL_ERROR "Waveform holds more than the requested instance:\n${wave}")
    endif()
  elseif(probe MATCHES "^wavechanges")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Waveform probe failed ${rc} ${out} ${err}")
    endif()
    # The file was the same as from a writer that reads and compares every variable at every dump.
    set(expected c881047e1d1fdf680fc510a1f35900b02f4b1b07d35a996f423d4faf2af1c855)
    if(probe MATCHES "_4state$")
      set(expected 1c971499e28f8ab44a7bde07eeb5d8bdff5688d738507add86cacd67e03366d4)
    endif()
    file(SHA256 "${probe_work}/wavechanges.vcd" found)
    if(NOT found STREQUAL expected)
      message(FATAL_ERROR "The waveform changed: ${probe_work}/wavechanges.vcd")
    endif()
  elseif(probe STREQUAL "savestate")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "" OR NOT err STREQUAL "")
      message(FATAL_ERROR "The model didn't stop to save its state ${rc} ${out} ${err}")
    endif()
    # After three clock edges, at time 30
    file(READ "${probe_work}/state.vcd" wave)
    string(REPEAT "0" 96 zeros)
    foreach(entry "wide.1.=b1${zeros}100" "down.3.=b0*1011010" "down.2.=b0*10" "entry=b0*101" "level=r3.5" "n=b0*11"
        "small_count=b0*11" "long_count=b0*11")
      string(REGEX MATCH "^([^=]+)=(.+)$" entry "${entry}")
      set(name "${CMAKE_MATCH_1}")
      set(value "${CMAKE_MATCH_2}")
      if(NOT wave MATCHES "[$]var [a-z]+ [0-9]+ ([^ ]+) ${name} ")
        message(FATAL_ERROR "The saved state lacks '${name}':\n${wave}")
      endif()
      set(code "${CMAKE_MATCH_1}")
      string(FIND "${wave}" "$enddefinitions" start)
      string(SUBSTRING "${wave}" ${start} -1 body)
      string(REGEX MATCHALL "[br][0-9.]+ [^\n]+" lines "${body}")
      set(found)
      foreach(line IN LISTS lines)
        if(line MATCHES "^([br][0-9.]+) (.+)$" AND CMAKE_MATCH_2 STREQUAL code)
          set(found "${CMAKE_MATCH_1}")
        endif()
      endforeach()
      if(NOT found MATCHES "^${value}$")
        message(FATAL_ERROR "The saved state has '${found}' for '${name}', not '${value}':\n${wave}")
      endif()
    endforeach()
  elseif(probe STREQUAL "settledchecks")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "sel 0\nsel 1\nsel 2\nsel 3\nSETTLEDCHECKS_OK\nsel 0" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Settled checks mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "combeffects")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL "show 2\nshow 10\nshow 12\nCOMBEFFECTS_OK" OR NOT err STREQUAL "")
      message(FATAL_ERROR "Combinational effects mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "objectprint")
    set(expected "'{name:\"n\", r:1.5, child:$unit::Sub, arr:'{'h0, 'h0}}\nOBJECTPRINT_OK")
    if(NOT rc STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
      message(FATAL_ERROR "Object printing mismatch ${rc} ${out} ${err}")
    endif()
  elseif(probe MATCHES "^unique0_fail(_4state)?$")
    if(NOT rc STREQUAL "1" OR NOT "${out}" MATCHES "BEFORE_FAIL top[.]t" OR
       NOT "${out}" MATCHES "Assertion failed in top[.]t: unique0 case, but multiple matches found for '1'h1'" OR
       NOT "${out}" MATCHES "csharp_${probe}[.]sv:12: Verilog [$]stop" OR
       "${out}${err}" MATCHES "UNREACHABLE")
      message(FATAL_ERROR "Incorrect unique0 case handling ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "uniqueif_fail")
    if(NOT rc STREQUAL "1" OR NOT "${out}" MATCHES "BEFORE_FAIL" OR
       NOT "${out}" MATCHES "Assertion failed in top[.]t: 'unique if' statement violated" OR
       NOT "${out}" MATCHES "csharp_uniqueif_fail[.]sv:6: Verilog [$]stop" OR
       "${out}${err}" MATCHES "UNREACHABLE")
      message(FATAL_ERROR "Incorrect uniqueif fail handling ${rc} ${out} ${err}")
    endif()
  elseif(probe STREQUAL "stop")
    if(NOT rc STREQUAL "1" OR "${out}${err}" MATCHES "UNREACHABLE" OR
       NOT "${out}${err}" MATCHES "csharp_stop.sv:4: Verilog [$]stop")
      message(FATAL_ERROR "Incorrect stop handling ${rc} ${out} ${err}")
    endif()
  elseif(NOT rc STREQUAL "3" OR NOT err MATCHES "VSIM_MISSING_FINISH")
    message(FATAL_ERROR "Quiescent model incorrectly accepted ${rc} ${out} ${err}")
  endif()
  message(STATUS "C# ${probe} verified with exit ${rc}")
endforeach()
