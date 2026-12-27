// `item.index` is always 0 in `sum() with (...)` of a fixed array.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; int f[4]='{1,1,1,1}; int r; initial begin #1 r=f.sum with (item*item.index); `C(r,6) r=f.sum with (item.index==2 ? 5:0); `C(r,5) end endmodule
