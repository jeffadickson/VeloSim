// `a <= #12 v` loses a value that still waits when the next one is stored.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; logic clk=0; always #5 clk=~clk; logic [7:0] a=0,s=0; int n=0; always @(posedge clk) begin n<=n+1; a<=#12 n+1; end initial begin #24 `C(a,1) #10 `C(a,2) #10 `C(a,3) $finish; end endmodule
