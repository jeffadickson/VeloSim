// Generated with --early-disable-iff: disable iff reads the values before the updates of the clock tick.
module t;
  logic clk = 0;
  always #5 clk = ~clk;
  int cyc = 0;
  logic off = 0;
  int at_rise = 0, at_fall = 0, sampled_rise = 0, sampled_fall = 0;
  always @(posedge clk) begin
    cyc <= cyc + 1;
    off <= cyc == 4;  // Rises in the clock tick that sees cyc 4, falls in the next one.
  end
  assert property (@(posedge clk) disable iff (off) cyc != 4) else at_rise++;
  assert property (@(posedge clk) disable iff (off) cyc != 5) else at_fall++;
  assert property (@(posedge clk) disable iff ($sampled(off)) cyc != 4) else sampled_rise++;
  assert property (@(posedge clk) disable iff ($sampled(off)) cyc != 5) else sampled_fall++;
  initial begin
    repeat (10) @(posedge clk);
    #1;
    if (at_rise != 1 || at_fall != 0 || sampled_rise != 1 || sampled_fall != 0) begin
      $display("%0d %0d %0d %0d", at_rise, at_fall, sampled_rise, sampled_fall);
      $stop;
    end
    $display("DISABLE_EARLY_OK");
    $finish;
  end
endmodule
