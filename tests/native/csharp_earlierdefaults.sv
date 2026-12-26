module t;
  typedef struct packed {logic [15:0] a; logic [179:0] b;} s_t;
  function automatic int f(input logic [3:0][7:0] n0, input int n1 = n0[2][3:0] + 1); return n1; endfunction
  function automatic int g(input s_t n0, input int n1 = n0.b[7:0] + n0.a); return n1; endfunction
  class C; int v; function new(input logic [3:0][7:0] n0, input int n1 = n0[2][3:0] + 1); v = n1; endfunction endclass
  class D; int v; function new(input s_t n0 = '{16'd3, 180'd9}, input int n1 = n0.b[7:0] + n0.a); v = n1; endfunction 
   function int m(input s_t n0, input int n1 = n0.b[7:0] + n0.a); return n1; endfunction endclass
  class E extends C; function new(); super.new(32'h01030507); endfunction endclass
  C c; D d; E e; int i = 2; int k = 32'h01020304; s_t s = '{16'd3, 180'd4};
  initial begin $display("%0d %0d", f(k), g(s)); c = new(k); d = new(s); $display("%0d %0d", c.v, d.v);
   d = new; $display("%0d %0d", d.v, d.m(s)); e = new; $display("%0d", e.v); c = new(i); $display("%0d", c.v); $finish; end
endmodule
