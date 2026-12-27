// A method of a class inside a module reads the signals of another instance of the module.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module m #(parameter int P=0)(output int o); int s; initial s=P; class C; function int get(); return s; endfunction endclass C c=new; initial begin #1 o=c.get(); end endmodule
module t; int a,b; m #(.P(0)) u1(a); m #(.P(0)) u2(b); initial begin u2.s=7; #0 u2.s=7; #2 `C(a,0) `C(b,7) end endmodule
