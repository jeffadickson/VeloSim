// `sort`, `rsort`, `min` and `max` of a queue take negative numbers for the largest.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; logic signed [7:0] q[$]='{3,-2,1}; logic signed [7:0] r[$]; initial begin #1 r=q.min(); `C(r[0],8'hfe) r=q.max(); `C(r[0],8'h3) q.sort(); `C(q[0],8'hfe) q.rsort(); `C(q[0],8'h3) end endmodule
