// Reproducer only. The current two-state model lacks NBA storage for both actions.
module t(input bit clk, input bit ok, input bit reset);
  int passes;
  int failures;
  int sampled;
  assert property (@(posedge clk) disable iff (reset) ok)
    passes <= passes + 1;
  else
    failures <= failures + 1;
  always @(posedge clk) sampled <= failures;
  always @(negedge clk) $display("%0d %0d %0d", passes, failures, sampled);
endmodule
