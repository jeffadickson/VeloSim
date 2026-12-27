// A calculated argument of `super.new` with over 64 bits.
// In Verilator 5.050: bad C++, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; class B; logic [99:0] v; function new(logic [99:0] x); v=x; endfunction endclass class D extends B; function new(logic [99:0] x); super.new(x+1); endfunction endclass D d; initial begin d=new(100'h123456789abcdef0123456789); `C(d.v,100'h123456789abcdef012345678a) end endmodule
