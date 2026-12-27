// `q = '{a}` keeps more bits than an element of the queue has.
// In Verilator 5.050: wrong result, only with -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; bit [2:0] q[$]; bit [2:0] d[]; logic [7:0] a=8'hfd; int s; initial begin #1 q='{a}; s=q[0]; `C(s,5) d='{a,a+1}; s=d[1]; `C(s,6) end endmodule
