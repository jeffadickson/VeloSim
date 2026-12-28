// The value of a clocking output with a skew, `output #4 q`, arrives after all processes that are active at that time (Re-NBA region, IEEE 1800-2023
// 14.16). A process that an event wakes at the same time has to read the old value.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t;
  logic clk = 0; logic [7:0] q = 0, a = 1, seen [64]; event e;
  clocking cb @(posedge clk); output #4 q; endclocking
  always @(posedge clk) begin cb.q <= a; a <= a + 1; end
  initial forever begin #4; -> e; end
  always @(e) seen[$time] = q;
  initial begin #16 clk = 1; #16 clk = 0; #16 clk = 1; #15 `C(seen[16], 0) `C(seen[20], 0) `C(seen[24], 1) `C(seen[52], 1) `C(seen[56], 2) $finish; end
endmodule
