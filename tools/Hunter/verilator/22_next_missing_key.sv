// `next` and `prev` of an associative array find nothing if the key itself isn't in it.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; int m[int]; int k,r; initial begin m[1]=1; m[5]=1; k=3; r=m.next(k); `C(r,1) `C(k,5) k=3; r=m.prev(k); `C(r,1) `C(k,1) end endmodule
