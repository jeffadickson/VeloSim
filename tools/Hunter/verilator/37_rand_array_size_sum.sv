// `d.sum() with (int'(item)) <= 60` in a constraint makes every draw fail.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; class C; rand bit [3:0] d[]; constraint k {d.size() inside {[1:4]}; d.sum() with (int'(item)) <= 60;} endclass C c=new; int bad=0; initial begin repeat(16) begin if (!c.randomize()) bad++; else if (!(c.d.size() inside {[1:4]})) bad++; end `C(bad,0) end endmodule
