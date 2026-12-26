// Arguments that an implied or a written super.new() leaves out, also in an extends clause, get their defaults, which may read earlier arguments.
module t;
  typedef struct packed {logic [7:0] f0; logic f1; logic signed [7:0] f2; logic [7:0] f3;} s0_t;
  class B #(parameter int N = 6, parameter type T = int); int v;
    function new(input s0_t n0 = 25'h1a5, input logic [7:0] n1 = {n0.f3[7:0]}, int n2 = n1 + N); v = n0 * 1 + n1 * 1000 + n2 * 1000000; endfunction
  endclass
  typedef B #(17, logic [7:0]) b_t;
  class D0 extends b_t; endclass
  class D1 extends b_t; function new(); endfunction endclass
  class D2 extends b_t; function new(); super.new(); endfunction endclass
  class D3 extends b_t; function new(s0_t k); super.new(k); endfunction endclass
  class D4 extends b_t (25'h7); endclass
  class D5 extends b_t; function new(int k); super.new(k, k + 1); endfunction endclass
  class D6 extends D0; endclass
  D0 d0 = new; D1 d1 = new; D2 d2 = new; D3 d3 = new(9); D4 d4 = new; D5 d5 = new(4); D6 d6 = new;
  initial begin $display("%0d %0d %0d %0d", d0.v, d1.v, d2.v, d3.v); $display("%0d %0d %0d", d4.v, d5.v, d6.v); $finish; end
endmodule
