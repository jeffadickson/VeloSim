# Keep the runtime trace independent of generated names and expression order.
string(RANDOM LENGTH 12 run)
set(root "${OUT}/${run}")
file(MAKE_DIRECTORY "${root}")
file(WRITE "${root}/update.sv" [=[
module t;
  class Counter;
    int calls;
    function int next_idx();
      next_idx = calls;
      calls++;
    endfunction
  endclass
  Counter c;
  int a[4];
  int prior_value;
  int new_value;
  initial begin
    c = new();
    a[0] = 50;
    a[1] = 60;
    a[2] = 70;
    a[3] = 80;
    a[c.next_idx()]++;
    --a[c.next_idx()];
    prior_value = a[c.next_idx()]--;
    new_value = ++a[c.next_idx()];
    $display("A %0d %0d %0d %0d %0d %0d %0d", c.calls, a[0], a[1], a[2], a[3], prior_value, new_value);
    a[c.next_idx()] += 2;
    $display("B %0d %0d", c.calls, a[0]);
    c.calls = 0;
    a[c.next_idx()] += 3;
    $display("C %0d %0d", c.calls, a[0]);
    // Count both calls without assuming their relative execution order.
    a[c.next_idx()] = a[c.next_idx()] + 1;
    $display("D %0d", c.calls);
    // An invalid destination suppresses the write only, never the RHS.
    c.calls = 0;
    a[9] = c.next_idx();
    a[3] = c.next_idx();
    $display("E %0d %0d", c.calls, a[3]);
    $finish;
  end
endmodule
]=])
execute_process(COMMAND "${CC_MODEL}" --binary --top t --prefix Vprobe
  --Mdir "${root}/model" "${root}/update.sv"
  RESULT_VARIABLE rc ERROR_VARIABLE err TIMEOUT 150)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "indexed update build: ${rc} ${err}")
endif()
execute_process(COMMAND "${root}/model/Vprobe${EXT}" RESULT_VARIABLE rc
  OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
string(REPLACE "\r" "" out "${out}")
string(STRIP "${out}" out)
if(NOT rc STREQUAL "0" OR NOT out STREQUAL "A 4 51 59 69 81 70 81\nB 5 51\nC 1 54\nD 3\nE 2 1")
  message(FATAL_ERROR "indexed update trace: ${rc} ${out} ${err}")
endif()
