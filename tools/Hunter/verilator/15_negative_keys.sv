// Associative arrays put negative keys after the positive ones.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; int m[int]; int k; initial begin m[-5]=1; m[3]=2; m[-1]=3; void'(m.first(k)); `C(k,-5) void'(m.last(k)); `C(k,3) end endmodule
