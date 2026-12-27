// What an array of instances may be connected to: a bit, an element, a row, a member or any value, for all or in parts.
module m(input logic a); initial #1 $display("%m %b", a); endmodule
module w4(input logic [3:0] a); initial #1 $display("%m %h", a); endmodule
module inputs;
  typedef struct packed {logic f; logic [3:0] n; logic [7:0] b;} s_t;
  typedef struct {logic f; logic [3:0] n; logic [7:0] b; logic [3:0] u [2];} us_t;
  logic [7:0] v = 8'h04; logic u [4] = '{0, 1, 1, 0}; logic [3:0][7:0] r = 32'h12345678; s_t s = '{1, 4'ha, 8'h5c}; us_t us = '{1, 4'hb, 8'h6d, '{4'h1, 4'h2}};
  logic [3:0] g [2][3] = '{'{1, 2, 3}, '{4, 5, 6}}; int i = 2;
  function automatic logic [7:0] f(input logic [7:0] x); return x + 1; endfunction
  m x1[0:1](v[2]); m x2[0:1](u[2]); m x3[0:1](r[1][2]); m x4[0:1]({v[2]}); m x5[0:1](.a(v[2])); m x6[0:1](v[i]); m x7[1:0](s.f); m x8[1:0](us.f);
  w4 y1[0:1](r[1]); w4 y2[0:1](s.b); w4 y3[0:1](us.b); w4 y4[0:1](s.n); w4 y5[0:1](g[1][2]); w4 y6[0:1](r[i]); w4 y7[0:1](f(v)); w4 y8[0:1](r[1][7:4]); w4 y9[0:1](us.u[1]);
  w4 z1[0:1](us.b[5:2]); w4 z2[0:1]((v)); w4 z3[0:2](g[1]); w4 z4[0:1](us.u); w4 z5[0:1](8'(i)); w4 z6[0:1](i == 2 ? v : 8'h77);
endmodule
module o1(output logic q); assign q = 1; endmodule
module o4(output logic [3:0] q, input logic [3:0] a); assign q = a + 1; endmodule
module outputs;
  typedef struct {logic [3:0] u [3:2]; logic [3:0] w [2][2];} us_t;
  us_t us = '{'{4'h1, 4'h2}, '{'{3, 4}, '{5, 6}}}; us_t ua [2]; logic [3:0] g [2][3] = '{'{1, 2, 3}, '{4, 5, 6}}, h [2][3]; logic [3:0][7:0] r; logic [7:0] b; logic [3:0] n, n2, n4; logic [3:0][7:0] r2; logic [0:1][0:7] r3; struct packed {logic [7:0] b; logic [3:0] n;} s; logic [1:0][1:0] n3; localparam k2 = 1; int k = 1;
  o4 a1[0:2](h[1], g[0]); o4 a2[1:0](r[2], us.u); o4 a3[1:0](r[3], us.w[1]); o4 a4[0:1](b, us.w[k]); o1 a5[3:0](n); o1 a6[7:0](r[0]); o4 a7[0:1](r[1], ua[1].u); o4 a9[0:7](r2, 4'h3); o4 b1[0:1](s.b, 4'h5); o4 b2[0:3](r3, {r2[0], b}); o4 b3[1:0]({n2, n4}, 4'h7); o1 b4[1:0](n3[k2]);
  o4 a8[0:2](h[0], g[k]);
  initial begin ua[1].u = '{8, 9}; #1 $display("%h %h %h | %h %h %h", h[0][0], h[0][1], h[0][2], h[1][0], h[1][1], h[1][2]); $display("%h %h %h", r, b, n); $display("%h %h %h %h %b", r2, r3, s, {n2, n4}, n3); end
endmodule
module t; inputs i(); outputs o(); initial #2 $finish; endmodule
