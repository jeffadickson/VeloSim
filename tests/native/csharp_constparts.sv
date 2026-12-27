// Parts of constant arrays and structures: ranges of elements, rows, members with several dimensions, and how %p prints them.
package cp; typedef logic [1:0][7:0] r_t; typedef enum logic [2:0] {A, B, C, D} e_t; typedef struct packed {logic [3:0] p, q; } k_t; typedef struct packed {k_t [1:0] k; e_t e;} n_t;
 typedef struct {r_t a[1:0]; logic signed [3:0] s[0:2][2:1]; e_t e[2]; int b;} s_t; typedef struct {n_t n[2]; s_t s; bit f;} o_t; typedef struct {s_t s[2]; r_t [1:0] w[2];} v_t; localparam s_t P = '{a: '{0: 5, 1: '{1, 2}}, s: '{'{-1, 2}, '{2{3}}, '{1: 4, 2: -5}}, e: '{C, D}, b: 9}; endpackage
module nested; import cp::*;
 localparam o_t O = '{n: '{'{k: '{'{1, 2}, 8'h34}, e: B}, '{k: 0, e: A}}, s: '{a: '{default: 16'h1234}, s: '{default: '{1, -2}}, e: '{default: B}, b: 77}, f: 1};
 localparam v_t V = '{s: '{P, '{a: '{'{8'h11, 8'h22}, 3}, s: '{default: -1}, e: '{A, B}, b: 1}}, w: '{'{16'h1, '{2, 3}}, 32'h89abcdef}};
 localparam int Q = P.s[2][2]; localparam s_t G[2] = '{P, P}; logic [P.b-1:0] wide;
 o_t o; v_t v; s_t s;
 initial begin
  s = '{a: '{0: 5, 1: '{1, 2}}, s: '{'{-1, 2}, '{2{3}}, '{1: 4, 2: -5}}, e: '{C, D}, b: 9};
  o = '{n: '{'{k: '{'{1, 2}, 8'h34}, e: B}, '{k: 0, e: A}}, s: '{a: '{default: 16'h1234}, s: '{default: '{1, -2}}, e: '{default: B}, b: 77}, f: 1};
  v = '{s: '{P, '{a: '{'{8'h11, 8'h22}, 3}, s: '{default: -1}, e: '{A, B}, b: 1}}, w: '{'{16'h1, '{2, 3}}, 32'h89abcdef}};
  $display("%p", P); $display("%p", s); $display("%p", O); $display("%p", o); $display("%p", V); $display("%p", v); $display("%0d %0d", Q, $bits(wide));
  foreach (s.s[i, j]) $display("%0d %0d %0d %0d", i, j, P.s[i][j], s.s[i][j]); for (int i = 0; i < 2; i++) $display("%h %h %h %h %s %s", P.a[i], s.a[i], V.w[i], v.w[i], $sformatf("%0d",P.e[i]), $sformatf("%0d",s.e[i]));
  $display("%h %h %h %h", O.n[0].k[1].q, o.n[0].k[1].q, O.s.a[0][1], o.s.a[0][1]); $display("%0d %0d %h %h", V.s[1].s[1][2], v.s[1].s[1][2], V.s[0].a[1], v.s[0].a[1]); $display("%p", G[1]);
 end endmodule
module ranges; localparam logic [7:0] T[0:2][5] = '{default: 7'h7d}; localparam int U[2][3][4] = '{'{'{1,2,3,4},'{5,6,7,8},'{9,10,11,12}},'{'{13,14,15,16},'{17,18,19,20},'{21,22,23,24}}}; localparam int D[1:0][4:1] = '{'{1,2,3,4},'{5,6,7,8}};
 logic [7:0] x [2]; int y[2], z[2][4], i = 1, w[2]; initial begin x = T[1][3:4]; $display("%p", x); y = U[1][2][1:2]; $display("%p", y); z = U[1][0:1]; $display("%p", z); y = U[1][1][1+:2]; $display("%p", y); w = D[0][3:2]; $display("%p", w); w = D[1][4-:2]; $display("%p", w); foreach (z[k]) z[k] = U[k][2]; $display("%p", z); $display("%0d", y == U[0][0][1:2]); end endmodule
module values; typedef struct {int a[1:0]; logic signed [3:0] s[0:2][2:1]; int b;} s_t; localparam s_t P = '{a: '{5, 6}, s: '{'{-1, 2}, '{3, 3}, '{-5, 4}}, b: 9}; typedef struct {int a[2]; int b;} q_t; localparam q_t U = '{a: '{5, 6}, b: 9};
 localparam int Q0 = U.a[1], Q1 = P.a[1], Q2 = P.s[2][2], Q3 = P.b; localparam q_t G[2] = '{U, U}; logic [U.a[0]:0] w; localparam int R[2] = U.a; localparam logic signed [3:0] SS = P.s[0][1];
 initial begin $display("%0d %0d %0d %0d %0d", Q0, Q1, Q2, Q3, $bits(w)); $display("%p", G); $display("%p", G[1]); $display("%p %0d", R, SS); $display("%p", P.s[1]); $display("%p", U.a); end endmodule
module printed; typedef struct {int a[2]; int b;} q_t; typedef struct {q_t q; int c[2][2]; } r_t; localparam q_t U = '{a: '{5, 6}, b: 9}; localparam q_t G[2] = '{U, U}; localparam r_t R = '{q: '{a: '{5, 6}, b: 9}, c: '{'{1, 2}, '{3, 4}}};
 initial begin $display("%p", U); $display("%p", G[1]); $display("%p", U.a); $display("%p", R.q); $display("%p", R.c); $display("%p", R.c[1]); $display("%p", G[1].a); end endmodule
module packedrows; typedef logic [1:0][7:0] r_t; typedef struct {r_t a [0:1]; int b;} s_t; localparam s_t x = '{a: '{1'b0, 5}, b: 3}; typedef struct packed {logic [3:0] p, q;} k_t; typedef struct {k_t k[2]; string s; real r; int m[2][2];} v_t; localparam v_t v = '{k: '{8'h12, '{3, 4}}, s: "ab", r: 1.5, m: '{'{1, 2}, '{3, 4}}}; localparam s_t z[2] = '{'{'{1, 2}, 3}, '{b: 4, a: '{default: 7}}};
 localparam s_t dd = '{default: 1}; int n = 5; s_t vv;
 initial begin $display("%p", x); $display("%p", v); $display("%p", z); $display("%p", dd); $display("%h %h %0d", x.a[1], x.a[1][0], x.b); $display("%h", z[1].a[0][1]); vv = '{a: '{1'b0, 5}, b: 3}; $display("%p", vv); vv = '{a: '{n, 5}, b: n}; $display("%p", vv); end endmodule
module calculated;
  localparam int T[2][3] = '{'{80, 7, -70}, '{11, 22, -68}};
  int k[2], r[3]; logic i = 1; logic j = 0;
  initial begin
    #1; k = T[1][1:2]; $display("%0d %0d", k[0], k[1]);
    k = T[i][1:2]; $display("%0d %0d", k[0], k[1]);
    k = T[j][0:1]; $display("%0d %0d", k[0], k[1]); k = T[0][0:1]; $display("%0d %0d", k[0], k[1]);
    r = T[i]; $display("%p", r);
  end
endmodule
module t; calculated i_calculated(); nested i_nested(); ranges i_ranges(); values i_values(); printed i_printed(); packedrows i_packedrows();   initial #1000 $finish;
endmodule
