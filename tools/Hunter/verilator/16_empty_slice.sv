// Slices of an empty queue, or with an index outside, crash the program.
// In Verilator 5.050: crash, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; int q[$],r[$]; int i=0; initial begin #1 r=q[0:1]; `C(r.size(),0) q='{1,2,3}; r=q[2:1]; `C(r.size(),0) r=q[1:7]; `C(r.size(),2) i=-1; r=q[i:1]; `C(r.size(),2) end endmodule
