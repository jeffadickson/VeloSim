// `always @(s.f)` also runs when another field of `s` changes.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; struct packed {logic [3:0] f,g;} s=0; logic [7:0] q; always @(s.f) q={s.f,s.g}; initial begin #1 s.g=5; #1 `C(q,8'h00) s.f=1; #1 `C(q,8'h15) s.g=2; #1 `C(q,8'h15) end endmodule
