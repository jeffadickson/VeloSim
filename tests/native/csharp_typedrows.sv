// Patterns with a type, positions, repeated rows and rows of variables for arrays with several dimensions.
package p; typedef int g_t[2:1][0:2]; typedef string n_t[1:0][2]; typedef enum {A, B, C} e_t; typedef e_t c_t[e_t]; endpackage
module sub(input p::g_t g); initial #2 $display("%p", g); endmodule
module kinds; import p::*; typedef int h_t[2][2][2]; h_t h; g_t g; n_t n; localparam g_t K = g_t'{1: '{1, 2, 3}, 2: '{2: 9, default: 8}}; int k = 3, row[0:2] = '{4, 5, 6};
 function automatic int total(g_t a); total = 0; foreach (a[i, j]) total = total * 10 + a[i][j]; endfunction
 function automatic g_t make(int x); return g_t'{2: '{x, x + 1, x + 2}, 1: '{default: x}}; endfunction
 sub s(g_t'{1: '{1, 2, 3}, 2: '{4, 5, 6}});
 initial begin h = '{2{'{2{'{1, 2}}}}}; $display("%p", h); h = h_t'{default: 4}; $display("%p", h); h = h_t'{1: '{default: 7}, default: 1}; $display("%p", h);
 $display("%p", K); g = g_t'{1: row, 2: '{k, k + 1, k + 2}}; $display("%p", g); n = n_t'{0: '{"a", "b"}, 1: '{1: "d", 0: "c"}}; $display("%p", n);
 $display("%0d", total(g_t'{1: '{1, 2, 3}, 2: '{4, 5, 6}})); g = make(5); $display("%p", g); g <= g_t'{1: '{0: k, default: 0}, 2: '{3{k}}}; #1 $display("%p", g); g = p::g_t'{'{3{1}}, '{3{2}}}; $display("%p", g); end
endmodule
module rows; typedef int g_t[2:1][0:2]; g_t g; int k = 3, row[0:2] = '{4, 5, 6}, rd[2:0] = '{7, 8, 9}, m[2][0:2];
 initial begin g = '{row, '{1, 2, 3}}; $display("%p", g); g = '{'{1, 2, 3}, row}; $display("%p", g); g = '{rd, row}; $display("%p", g); g = '{g[1], g[2]}; $display("%p", g); m = '{default: row}; $display("%p", m); m = '{1: row, 0: '{1, 2, 3}}; $display("%p", m); g = g_t'{row, '{1, 2, 3}}; $display("%p", g); end endmodule
module levels; typedef logic signed [7:0] r_t [3:1]; typedef r_t a_t [0:1]; typedef struct {int a; r_t r;} s_t; typedef int g_t[2][2]; typedef g_t h_t[2];
 a_t x, y; s_t s; h_t h; initial begin x = a_t'{0: '{0, 0, 1}, 1: '{0, 0, 2}}; $display("%p", x); x = a_t'{1: '{3: 4, default: 7}, default: '{1, 2, 3}}; $display("%p", x); x = a_t'{'{0, 0, 1}, '{1: 5, 2: 6, 3: 7}}; $display("%p", x); y = a_t'{default: '{default: 9}}; $display("%p", y); s = s_t'{a: 1, r: '{3, 4, 5}}; $display("%p", s); h = h_t'{0: '{'{1,2},'{3,4}}, 1: '{1: '{5,6}, 0: '{7,8}}}; $display("%p", h); h = h_t'{2{'{2{'{1, 2}}}}}; $display("%p", h); end endmodule
module repeats;
  typedef int a_t [0:2]; typedef a_t b_t [1:4]; typedef struct {int a; int b[2];} s_t; typedef s_t sa_t[2]; typedef b_t c_t [2];
  b_t y; sa_t s; c_t c; int n = 3;
  initial begin y = b_t'{4{'{default: 1}}}; $display("%0d %p", y[2][1], y); y = b_t'{2{'{1, 2, 3}, '{3{n}}}}; $display("%p", y);
   s = sa_t'{2{'{n, '{default: 5}}}}; $display("%p", s); c = c_t'{2{'{4{'{default: 2}}}}}; $display("%p", c); y = '{4{'{default: 6}}}; $display("%p", y); end
endmodule
module t; repeats i_repeats(); kinds i_kinds(); rows i_rows(); levels i_levels();   initial #1000 $finish;
endmodule
