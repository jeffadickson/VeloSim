// A drive of a bit outside of a clocking output, such as `cb.v[8] <= 1` for four bits, does nothing (IEEE 1800-2023 11.5.1). Here it sets another bit.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t;
  logic clk = 0; logic [3:0] v = 0; int i = 8;
  clocking cb @(posedge clk); output #0 v; endclocking
  always @(posedge clk) begin cb.v[i] <= 1; i <= i + 1; end
  initial begin repeat (6) #1 clk = ~clk; #1 `C(v, 0) end
endmodule
