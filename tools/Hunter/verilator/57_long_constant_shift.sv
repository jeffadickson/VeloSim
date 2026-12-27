// A negative number of up to 31 bits that is shifted by a constant of 32 or more, such as `r >>> 32`, becomes 0 instead of -1.
// In Verilator 5.050: wrong result with -O0 and -O3. With -O3 it is right if Verilator knows the number, too. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t;
  logic clk = 0; logic signed [7:0] r = 5; logic signed [30:0] s = 5; logic signed [39:0] q = 5;
  always @(posedge clk) begin r <= -100; s <= -100; q <= -100; end
  initial begin #1 clk = 1; #1 `C(r >>> 32, 8'hff) `C(s >>> 32, 31'h7fffffff) `C(q >>> 9'd232, 40'hffffffffff) end
endmodule
