// Clock shapes the static calendar refuses: an oscillator whose clock is also
// written by a nonblocking assignment, a second time scale below the top, and
// a wait inside a loop. All of it has to run on one coroutine schedule.
`timescale 1ns/1ps
module fine(output logic q);
  timeunit 10ps; timeprecision 1ps;
  initial q = 0;
  always #1.5 q = ~q;
endmodule

module t;
  logic clk = 0, slow = 0, q;
  int edges = 0, fast = 0, seen = 0;
  fine f(q);
  always #5 clk <= ~clk;
  always #20 slow = ~slow;
  always @(posedge clk) edges <= edges + 1;
  always @(posedge q) if ($realtime < 0.2) fast++;
  initial begin
    for (int i = 0; i < 3; i++) begin
      @(posedge slow);
      seen += i;
    end
    wait (edges == 12);
    if ($time != 115 || seen != 3) $stop;
    // Rising edges at 15, 45, ... 195 ps.
    if (fast != 7) $stop;
    #0.0015;
    if ($realtime != 115.002) $stop;
    $display("GENERAL_SCHED_OK");
    $finish;
  end
endmodule
