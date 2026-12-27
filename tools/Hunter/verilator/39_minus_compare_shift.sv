// `(-(a <= b)) >> 1` keeps a bit too many.
// In Verilator 5.050: wrong result, only with -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; logic clk=0; logic signed [31:0] r=0; logic [31:0] u=0; logic signed k=0; logic [7:0] a=1,b=2; always @(posedge clk) begin r<=((-(k<=1'sd0))>>>1); u<=((-(a<=b))>>1); end initial begin #1 clk=1; #1 `C(r,32'h7fffffff) `C(u,32'h7fffffff) end endmodule
