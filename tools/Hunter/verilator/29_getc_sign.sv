// `s.getc(0) > m` compares as unsigned with a negative `m`.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; string s="ab"; int m=-5; initial begin #1 `C(s.getc(0)>m,1'b1) end endmodule
