// `always @(clk)` runs when clk changes, not before the host has set it. Here nclk is 1 from its declaration until clk rises,
// so it has no edge at time 0 in a four-state model either.
module t(input logic clk);
  logic nclk = 1; int n = 0, m = 0; int cyc = 0;
  always @(clk) nclk = ~clk;
  always_ff @(posedge nclk) n <= n + 1;
  always_ff @(negedge nclk) m <= m + 1;
  sub s(.clk(nclk)); sub u(.clk(1'b0)); sub v(.clk(1'b1));
  always @(posedge clk) begin cyc <= cyc + 1; if (n !== cyc || m !== cyc || s.k !== cyc || u.k !== 0 || v.k !== 0) $fatal(1, "%0d %0d %0d %0d %0d %0d", cyc, n, m, s.k, u.k, v.k);
    if (cyc == 3) begin $display("STARTCLOCK_4STATE_OK"); $finish; end end
endmodule
module sub(input logic clk); int k = 0; always_ff @(posedge clk) k <= k + 1; endmodule
