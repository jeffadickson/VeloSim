// A default of a constructor argument that reads an earlier argument.
// In Verilator 5.050: internal error, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; class C; int a,b; function new(int x, int y=x+1); a=x; b=y; endfunction endclass C c; initial begin c=new(4); `C(c.b,5) end endmodule
