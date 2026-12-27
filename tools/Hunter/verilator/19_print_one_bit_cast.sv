// `1'(a)` of a signed `a` prints all its bits.
// In Verilator 5.050: wrong result, only with -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; logic signed [7:0] a=-1; string s; initial begin #1 s=$sformatf("%0h",1'(a)); `C(s=="1",1'b1) $display("%b 1",1'(a)); end endmodule
