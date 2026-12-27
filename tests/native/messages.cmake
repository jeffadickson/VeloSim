# What a design prints stays as it is with LogForge linked and with VELOSIM_LOG, which adds a file with a JSON record for each
# line. The file has every line, in order, also when there are more than LogForge's queue holds and the design ends with $fatal.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/messages-${run}")
file(MAKE_DIRECTORY "${root}")
set(ENV{VELOSIM_CACHE} "${root}/cache")
unset(ENV{VELOSIM_LOG})
file(WRITE "${root}/t.sv" [=[
module t;
  int sparse[int];
  logic [7:0] rows[2];
  initial begin
    sparse[3] = 5;
    $writememh("no/such/folder/sparse.mem", sparse);
    $writememh("no/such/folder/rows.mem", rows);
    $write("one ");
    $write("line\n");
    #3 $warning("a warning");
    for (int i = 0; i < 100000; i++) $display("line %0d of \"many\"", i);
    #4 $error("an error");
    $fatal(1, "the end");
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --top t --prefix Vprobe -O1 --Mdir "${root}/model" "${root}/t.sv"
  RESULT_VARIABLE result ERROR_VARIABLE err OUTPUT_QUIET TIMEOUT 600)
if(NOT result STREQUAL "0")
  message(FATAL_ERROR "build: ${result} ${err}")
endif()
if(err MATCHES "go through LogForge")
  message(FATAL_ERROR "The connection to LogForge wasn't compiled: ${err}")
endif()

function(run id)
  execute_process(COMMAND "${root}/model/Vprobe${EXT}" RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 120)
  set(${id}_result "${result}" PARENT_SCOPE)
  set(${id}_out "${out}" PARENT_SCOPE)
  set(${id}_err "${err}" PARENT_SCOPE)
endfunction()
run(plain)
if(plain_result STREQUAL "0" OR NOT plain_out MATCHES "^one line\n.*line 0 of \"many\"\n.*line 99999 of \"many\"\n")
  string(SUBSTRING "${plain_out}" 0 500 start)
  message(FATAL_ERROR "Unexpected result: ${plain_result} [${start}] [${plain_err}]")
endif()
foreach(name sparse rows)
  if(NOT plain_err MATCHES "file not writable: no/such/folder/${name}.mem")
    message(FATAL_ERROR "No warning about ${name}.mem: [${plain_err}]")
  endif()
endforeach()
set(ENV{VELOSIM_LOG} "${root}/log.jsonl")
run(logged)
set(ENV{VELOSIM_LOG} "${root}/no/such/folder/log.jsonl")
file(WRITE "${root}/no" "a file, so that the folder can't be made")
run(refused)
unset(ENV{VELOSIM_LOG})
foreach(id logged refused)
  if(NOT ${id}_result STREQUAL plain_result OR NOT ${id}_out STREQUAL plain_out)
    message(FATAL_ERROR "${id}: another result or text on stdout, ${${id}_result} instead of ${plain_result}")
  endif()
endforeach()
if(NOT logged_err STREQUAL plain_err)
  message(FATAL_ERROR "VELOSIM_LOG changed stderr: [${logged_err}] instead of [${plain_err}]")
endif()

# Each line in the file is one JSON record.
file(STRINGS "${root}/log.jsonl" records REGEX "of ..many")
list(LENGTH records count)
if(NOT count EQUAL 100000)
  message(FATAL_ERROR "The log has ${count} of 100000 lines")
endif()
foreach(at 0 65535 65536 99999)
  list(GET records ${at} record)
  if(NOT record MATCHES "line ${at} of")
    message(FATAL_ERROR "Line ${at} of the log is out of order: ${record}")
  endif()
endforeach()
file(READ "${root}/log.jsonl" all)
foreach(text "one line" "a warning" "an error" "the end")
  if(NOT all MATCHES "${text}")
    message(FATAL_ERROR "The log lacks \"${text}\"")
  endif()
endforeach()
file(REMOVE_RECURSE "${root}")
