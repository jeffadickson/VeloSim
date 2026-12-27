// A nonblocking store uses the old value of an index that is forced.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; logic clk=0; logic [1:0] i=0; logic [7:0] m[4]; always @(posedge clk) m[i]<=8'h77; initial begin foreach(m[k]) m[k]=0; #1 force i=2; #1 clk=1; #1 `C(m[2],8'h77) `C(m[0],8'h0) end endmodule
