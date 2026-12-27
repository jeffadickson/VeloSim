// An assertion `a ##1 b |-> (c || d)` never fails.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; logic clk=0; logic c=0,d=0; int n=0,k=0; as: assert property (@(posedge clk) 1 ##1 1 |-> (c||d)) else n=n+1; ai: assert property (@(posedge clk) 1 ##1 1 |-> (k inside {5,6})) else k=k+0; initial begin repeat(5) begin #5 clk=1; #5 clk=0; end `C(n,4) end endmodule
