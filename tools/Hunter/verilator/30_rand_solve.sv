// `solve s before d` has no effect: `s` was 1 in 0 of 400 draws, where the standard asks for about half.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; class C; rand bit s; rand logic [7:0] d; constraint k {s -> d==0; solve s before d;} endclass C c=new; int bad=0,n=0; initial begin repeat(60) begin if (!c.randomize()) bad++; else if (c.s && c.d!=0) bad++; n+=c.s; end `C(bad,0) `C(n>12,1'b1) end endmodule
