// `->> event` never wakes anything.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; event e; int n=0; always @e n++; initial begin #1 ->> e; #1 ->>#2 e; #5 `C(n,2) end endmodule
