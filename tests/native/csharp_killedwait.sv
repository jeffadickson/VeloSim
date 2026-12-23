// Each iteration kills one process waiting on a clock that never toggles, one on an event that
// never fires and one in a long delay. The model must not keep them, and must keep live waiters.
module t;
  logic never = 0;
  event never_event, go;
  int n = 0, woken = 0;

  initial begin @(go); woken = woken + 1; end
  initial begin #3 @(go); woken = woken + 10; end
  initial begin #400001 woken = woken + 100; end

  always begin
    fork
      begin @(posedge never); $stop; end
      begin @(never_event); $stop; end
      begin #1000000000 $stop; end
      #5;
    join_any
    disable fork;
    n = n + 1;
    if (n == 100000) begin
      -> go;
      #1;
      if (woken != 111) $stop;
      $write("KILLEDWAIT_OK\n");
      $finish;
    end
  end
endmodule
