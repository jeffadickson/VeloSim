// $finish stops its own process. The rest of the time step still runs,
// including nonblocking updates and processes already running, and no later time does.
module t;
  bit clk = 0;
  int a = 0, b;
  assign b = a + 1;
  always #5 clk = ~clk;
  always @(posedge clk) a <= 7;
  initial begin
    #5;
    $finish;
    $display("UNREACHABLE");
  end
  initial #5 $write("PEER ");
  initial #6 $display("UNREACHABLE");
  // Nothing new wakes up: not a forked child, a zero delay, or an event.
  event e;
  initial #5 begin
    fork $display("UNREACHABLE"); join_none
    -> e;
    #0 $display("UNREACHABLE");
  end
  initial @e $display("UNREACHABLE");
  final if (a == 7 && b == 8 && $time == 5) $display("FINISH_STEP_OK");
endmodule
