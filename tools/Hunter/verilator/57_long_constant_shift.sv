// A negative number that is shifted by a constant of 32 or more, such as `r >>> 9'd232`, becomes 0 instead of -1.
// In Verilator 5.050: wrong result with -O0, for 8 and 40 bits and not for 32 or 80. Right with optimization. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t;
  logic signed [7:0] r = -100; logic signed [39:0] q = -100;
  initial begin #1 `C(r >>> 9'd232, 8'hff) `C(r >>> 9'd32, 8'hff) `C(q >>> 9'd232, 40'hffffffffff) end
endmodule
