// Array arguments: outputs start empty and are copied out at the end, inputs may be changed, maps keep their key type.
module part0; typedef bit [6:0] r_t[3]; typedef int q_t[$]; typedef string s_t[$]; typedef int m_t[int]; typedef int d_t[];
 task automatic o(input int x, output r_t y); if (x == 1) y[1] = 5; endtask
 function automatic int f(input int x, input q_t y); if (x[0]) y.push_back(x); y.push_front(9); foreach (y[k]) f = f * 10 + y[k]; endfunction
 function automatic int g(input s_t y); y.push_back("abc"); y[0] = "zz"; foreach (y[k]) g += y[k].len(); y.delete(); endfunction
 function automatic int h(input m_t y); y[4] = 6; foreach (y[k]) h = h * 10 + y[k]; y.delete(4); endfunction
 function automatic int e(input d_t y); y = new[y.size() + 1](y); y[0]++; foreach (y[k]) e = e * 10 + y[k]; endfunction
 task automatic u(inout q_t y, ref q_t z, output q_t w); void'(y.pop_front()); y.push_back(7); z.push_back(8); w.push_back(1); endtask
 initial #1 begin r_t a; q_t q, q2, q3; s_t s; m_t m; d_t d; a = '{1, 2, 3}; o(1, a); $display("%p", a); a = '{1, 2, 3}; o(0, a); $display("%p", a);
  q = '{1, 2}; $display("%0d %0d %p", f(3, q), f(4, q), q); s = '{"a", "b"}; $display("%0d %p", g(s), s); m[1] = 2; $display("%0d %p", h(m), m); d = '{4, 5}; $display("%0d %p", e(d), d);
  q2 = '{6}; q3 = '{5, 5}; u(q, q2, q3); $display("%p %p %p", q, q2, q3); end endmodule
module part1; typedef int r_t[3]; typedef int q_t[$]; r_t m = '{1, 2, 3}; q_t mq = '{1, 2, 3};
 task automatic rev(input r_t x, output r_t y); y[0] = x[2]; y[1] = x[1]; y[2] = x[0]; endtask
 task automatic seen(output r_t y); y[0] = m[0] + 10; y[1] = m[0] + 20; y[2] = m[1]; endtask
 task automatic both(inout r_t x, inout r_t y); x[0] = 7; y[1] = x[0]; y[2] = 9; endtask
 function automatic int late(input r_t x); m[0] = 50; return x[0]; endfunction
 task automatic qrev(input q_t x, output q_t y); for (int i = 0; i < x.size(); i++) y.push_front(x[i]); endtask
 function automatic int qlate(input q_t x); mq[0] = 50; mq.push_back(4); return x[0] * 10 + x.size(); endfunction
 function automatic r_t mk(input r_t x); for (int i = 0; i < 3; i++) mk[i] = x[2 - i]; endfunction
 task automatic ino(inout r_t y); y[0] = m[0] + 10; y[1] = m[0] + 20; endtask
 initial #2 begin rev(m, m); $display("%p", m); seen(m); $display("%p", m); both(m, m); $display("%p", m); $display("%0d %p", late(m), m); m = mk(m); $display("%p", m); ino(m); $display("%p", m);
  qrev(mq, mq); $display("%p", mq); $display("%0d %p", qlate(mq), mq);
  begin r_t l; l = '{1, 2, 3}; rev(l, l); $display("%p", l); l = mk(l); $display("%p", l); both(l, l); $display("%p", l); end
 end endmodule
module part2; typedef logic [1:0][0:0] q_t[$]; typedef logic [2:0] p_t[$];
 function automatic int f(input int x, input q_t y); if (x[0]) y.push_back(x); foreach (y[k]) f = f * 10 + $countones(y[k]); endfunction
 function automatic int g(input int x, input p_t y); y.push_back(x);  foreach (y[k]) g = g * 10 + $countones(y[k]); endfunction
 function automatic int h(input q_t y, ref q_t z); z[0][1] = 1; y[0][0] = ~y[0][0]; return y[0][1] * 2 + y[0] + z[0]; endfunction
initial #3 begin q_t q; p_t p; q = '{1, 3}; $display("%0d %0d", f(3, q), f(2, q)); $display("%0d", g(3, p)); $display("%0d %p", h(q, q), q); end endmodule
module part3; typedef string m_t[int]; m_t g; logic [79:0] w = 80'h5_0000_0000_0000_0003; typedef int k_t[bit [3:0]]; typedef int b_t[logic [69:0]]; typedef byte s_t[byte]; typedef enum bit [1:0] {A, B, C} e_t; typedef int z_t[e_t];
 function automatic string f(ref m_t y, input logic [79:0] w); m_t l; y[w] = "a"; l[w] = "b"; f = {y[3], l[3]}; endfunction
 function automatic int h(inout k_t y, input int x, ref b_t b, output s_t s, input z_t z); y[x] = 9; b[80'h0fff] = 4; s[x + 128] = 3; h = b.size() + s.size() + z[B]; foreach (s[k]) h = h * 100 + k; endfunction
 initial #4 begin k_t k; b_t b; s_t s; z_t z; int r; b[1] = 1; k[3] = 1; z[B] = 100; $display("%s %0d", f(g, w), g.exists(3)); r = h(k, 'h13, b, s, z); $display("%0d %p %p %p", r, k, b, s); end endmodule
module part4; int g = 3;
 function automatic void f(int x); string s[$] = '{$sformatf("%0d", x), "b"}; string z[2] = '{$sformatf("%0d", x + 1), "c"}; $display("%p %p", s, z); endfunction
 initial #5 begin
  automatic string a[1:0] = '{$sformatf("%0d", g), "q"}; automatic string b[1:0] = '{"m", "n"}; automatic string c[0:1] = '{$sformatf("%0d", g), "q"}; automatic int d[1:0] = '{7, 8};
  static string e[2:1] = '{"e2", "e1"};
  foreach (a[k]) $display("%0d %s %s %s %0d", k, a[k], b[k], c[k], d[k]);
  $display("%s %s", e[2], e[1]);
  a = '{"x", $sformatf("%0d", g)}; $display("%s %s", a[1], a[0]);
  f(5); f(6); end endmodule
module part5; typedef struct packed {logic [3:0] a; int b;} s_t; typedef struct {int a; string s;} us_t; class c; int v = 3; endclass
 task automatic o(input int x, output int y, output string s, output s_t r, output us_t u, output real d, output c h, output bit [99:0] w); if (x == 1) begin y = 5; r.a = 2; u.a = 4; w[70] = 1; end endtask
 function automatic int f(output int y); return 1; endfunction
 task fixed(input int x, output int y); if (x == 1) y = 5; endtask
 initial #6 begin int y; string s; s_t r; us_t u; real d; c h; bit [99:0] w; for (int k = 1; k >= 0; k--) begin y = 9; s = "q"; r = '1; u = '{8, "u"}; d = 2.5; h = new; w = '1; o(k, y, s, r, u, d, h, w); $display("%0d '%s' %h %0d %s %f %0d %h", y, s, r, u.a, u.s, d, h == null, w); fixed(k, y); $display("%0d", y); end
 y = 8; void'(f(y)); $display("%0d", y); end endmodule
module csharp_argumentcopies;
  part0 p0();
  part1 p1();
  part2 p2();
  part3 p3();
  part4 p4();
  part5 p5();
  initial #10 $finish;
endmodule
