// Negative four-state probe: coroutine fork/timing must reject under --four-state, never silently fall back to two-state.
module t;
  initial begin
    fork
      #1;
    join_none
    #2;
    $finish;
  end
endmodule
