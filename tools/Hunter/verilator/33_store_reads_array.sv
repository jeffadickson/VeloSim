// `a = '{a[3], a[2], a[1], a[0]}` overwrites elements before it has read them.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; logic [7:0] a[4]='{1,2,3,4}; initial begin #1 a='{a[3],a[2],a[1],a[0]}; `C(a[0],8'd4) `C(a[3],8'd1) `C(a[2],8'd2) end endmodule
