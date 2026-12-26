// The actions of many assertions, too many for one function: all run, in one batch, and what they assign counts.
module t;
  logic clk = 0; logic [9:0] n = 0, old = 0;
  logic [299:0] held = '0, broken = '0;
  int passes = 0, fails = 0;
  always #5 clk = !clk;
  always @(posedge clk) n <= n + 1;
  always @(negedge clk) old <= n;
  for (genvar i = 0; i < 300; i++) begin : g
    logic [31:0] seen = 0;
    a: assert property (@(posedge clk) n > 2 |-> n % 300 != i) begin
      held[i] <= 1; passes++;
    end else begin
      broken[i] <= 1; seen <= seen + 32'(old); fails++;
      if (i % 100 == 7) $display("%0t n %0d, bit %0d was %b, passes %0d", $time, old, i, broken[i], passes > 0);
    end
  end
  always @(negedge clk) begin
    if (n == 12) $display("held %0d broken %0d", $countones(held), $countones(broken));
    if (n == 620) begin
      $display("held %0d broken %0d passes %0d fails %0d seen %0d %0d", $countones(held), $countones(broken), passes, fails, g[7].seen, g[299].seen);
      $finish;
    end
  end
endmodule
