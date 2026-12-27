// The action of an assertion runs before other processes of the same clock edge read what it changes.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; logic clk=0; int c=0,d=0,bad=0; as: assert property (@(posedge clk) 0) else c = c+1; always @(posedge clk) begin d = d+1; if (c!=d-1) bad=bad+1; end initial begin repeat(5) begin #5 clk=1; #5 clk=0; end `C(c,5) `C(bad,0) end endmodule
