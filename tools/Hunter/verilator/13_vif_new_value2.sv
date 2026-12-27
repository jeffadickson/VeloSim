// A clocked block that reads through a virtual interface sees what another block stores at the same edge.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
interface b; logic [7:0] v=0; endinterface
module w(b i, input logic clk); always @(posedge clk) i.v<=i.v+1; endmodule
module t; logic clk=0; b i(); virtual b h=i; int bad=0; logic [7:0] k=0,s; w u(i,clk); always @(posedge clk) begin s<=h.v; if (h.v!==k) bad++; k<=k+1; end initial begin repeat(5) begin #5 clk=1; #5 clk=0; end `C(bad,0) `C(s,4) end endmodule
