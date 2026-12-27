// The action of `cover property` never runs.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; logic clk=0; int c=0; cp: cover property (@(posedge clk) 1) c = c+1; initial begin repeat(5) begin #5 clk=1; #5 clk=0; end `C(c,5) end endmodule
