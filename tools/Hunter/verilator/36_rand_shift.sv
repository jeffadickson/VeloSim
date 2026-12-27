// A shift in a constraint, `(f << 3) == 0` with a narrow `f`, makes every draw fail.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; class C; rand bit [1:0] f; rand bit [7:0] g; constraint k {(f<<3)==2'h0; g>f;} endclass C c=new; int bad=0; initial begin repeat(16) begin if (!c.randomize()) bad++; else if (!(c.g>c.f)) bad++; end `C(bad,0) end endmodule
