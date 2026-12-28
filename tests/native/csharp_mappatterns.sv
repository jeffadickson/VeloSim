// Patterns for elements of maps, queues and dynamic arrays that are arguments, results, members or properties: '1 fills the
// member it stands for. For an argument or a result it was once a single 1. Then stores through places of nested maps and
// maps in structures inside functions, which once vanished as stores to a variable that nothing reads.
module formals; typedef struct packed {logic [8:0] f0; logic [31:0] f1;} s_t; typedef s_t m_t[int]; m_t m; typedef struct packed {logic [2:0] a; s_t b; logic [69:0] w;} n_t; typedef n_t w_t[string]; w_t w; typedef s_t q_t[$]; typedef struct {s_t a; logic [6:0] k; int u[2];} u_t; typedef u_t um_t[int]; um_t um; typedef logic [39:0] lm_t[int];
  function automatic void d(ref m_t y); y[0] = '{f0:1, f1:'1}; y[1] = '{'1, 5}; y[2] = '{default:'1}; y[3] = '1; endfunction
  function automatic int in(input m_t y); y[0] = '{f0:1, f1:'1}; $display("in %h", y[0]); return y[0].f1 == '1; endfunction
  task automatic tk(inout m_t y); y[5] = '{'1, '1}; y[5].f0 = '1; y[6] = '{f1:'1, default:0}; #1; y[7] = '{'0, '1}; endtask
  task automatic ot(output m_t y); y[4] = '{'1, '0}; y[8] = '{f0:'x, f1:'1}; endtask
  function automatic m_t mk(int k); mk[k] = '{f0:2, f1:'1}; mk[k+1] = '{'1, 3}; endfunction
  function automatic void dw(ref w_t y); y["a"] = '{a:'1, b:'{f0:'1, f1:7}, w:'1}; y["b"] = '{'1, '{1, '1}, 4}; endfunction
  function automatic void du(ref um_t y); y[1] = '{a:'{f0:3, f1:'1}, k:'1, u:'{'1, 2}}; y[2].a = '{'1, '1}; y[2].k = '1; endfunction
  function automatic void dq(ref q_t y); y.push_back('{1, '1}); y[0] = '{'1, 1}; y = {y, '{f0:4, f1:'1}}; endfunction
  function automatic void dl(ref lm_t y); y[1] = '1; y[2] = {8'h1, 32'(y[1])}; endfunction
  class c; m_t f; static m_t g; um_t uu; function void s(); f[3] = '{f0:1, f1:'1}; g[3] = '{'1, 9}; this.f[4] = '{'1, '1}; uu[1] = '{a:'{2, '1}, k:'1, u:'{1, '1}}; endfunction endclass
  c o = new; q_t q; m_t e; lm_t lm;
  initial begin #1 d(m); $display("%p", m); $display("%0d", in(m)); tk(m); $display("%p", m); ot(e); #1 $display("%p", e); e = mk(3); $display("%p", e);
    dw(w); $display("%p", w); du(um); $display("%p", um); dq(q); $display("%p", q); o.s(); $display("%p %p %p", o.f, c::g, o.uu); o.f[8] = '{8, '1}; $display("%h", o.f[8]); dl(lm); $display("%p", lm);  end
endmodule
module shapes;
  typedef struct packed {logic [8:0] f0; logic [31:0] f1;} s_t; typedef s_t m_t[int]; typedef struct {int k; m_t m;} h_t;
  typedef logic [1:0][39:0] p_t; typedef p_t pm_t[int]; typedef s_t sm_t[string]; typedef s_t [1:0] sa_t; typedef sa_t am_t[int];
  typedef s_t d_t[]; typedef s_t x_t[2]; typedef enum logic [8:0] {A=3,B=4} e_t;
  function automatic void d(ref pm_t y, ref am_t z); y[0] = '{'1, 7}; y[1] = '{default:'1}; y[2][1] = '1; z[4] = '{'{1,'1}, '{'1,2}}; z[4][0] = '{3, '1}; z[5] = '{default:'{f0:1,f1:'1}}; endfunction
  function automatic void c(ref m_t y, input int k); y[k] = k > 2 ? '{1, '1} : '{'1, 2}; foreach (y[i]) if (i == 3) y[i] = '{f1:'1, f0:9}; y[k+10] = {9'd2, 32'd5}; y[k].f1 = '1; if (y.exists(k)) y[k] = s_t'{f0:4, f1:'1}; endfunction
  function automatic void s(inout sm_t y); string n = "q"; y[n] = '{f0:B, f1:'1}; y[{n, "z"}] = '{f0:'1, default:'1}; endfunction
  function automatic void h(ref h_t y); y.k = 3; y.m[1] = '{f0:2, f1:'1}; y.m[2] = '{'1, 1}; endfunction
  function automatic h_t hr(); hr.k = 4; hr.m[1] = '{f0:2, f1:'1}; endfunction
  function automatic void dd(ref d_t y); y[1] = '{f0:2, f1:'1}; y = new[3](y); y[2] = '{'1, '1}; endfunction
  function automatic d_t ddr(); ddr = new[2]; ddr[1] = '{f0:2, f1:'1}; endfunction
  function automatic x_t xr(); xr[1] = '{f0:2, f1:'1}; xr[0] = '{'1, 1}; endfunction
  function automatic void mq(ref s_t y[int][$]); y[1].push_back('{f0:2, f1:'1}); y[1][0] = '{f0:3, f1:'1}; y[2] = '{'{1, '1}, '{'1, 2}}; endfunction
  function automatic void mm(ref s_t y[int][int]); y[1][2] = '{f0:2, f1:'1}; y[3][4] = '{'1, 2}; endfunction
  function m_t st(); st[1] = '{f0:2, f1:'1}; endfunction
  class b; m_t f;  virtual function void put(ref m_t y); y[2] = '{f0:5, f1:'1}; endfunction endclass
  b o = new; pm_t p; am_t a; m_t m; sm_t w; h_t g; d_t v; x_t x; s_t q[int][$]; s_t r[int][int];
  initial begin #51 d(p, a); $display("%h %h %h", p[0], p[1], p[2]); $display("%h %h", a[4], a[5]);
   c(m, 3); $display("%p", m); c(m, 1); $display("%p", m); s(w); $display("%p", w); h(g); $display("%h %h", g.m[1], g.m[2]); g = hr(); $display("%h", g.m[1]);
   v = new[2]; dd(v); $display("%p", v); v = ddr(); $display("%h", v[1]); x = xr(); $display("%h %h", x[0], x[1]);
   mq(q); $display("%h %h %h", q[1][0], q[2][0], q[2][1]); mm(r); $display("%h %h", r[1][2], r[3][4]); m = st(); $display("%h", m[1]);
    o.put(m); $display("%h", m[2]);  end
endmodule
module members; typedef struct packed {logic [8:0] f0; logic [31:0] f1;} s_t; typedef s_t m_t[int]; typedef struct {int k; m_t m;} h_t; typedef struct {int k; int m[int];} i_t;
 function automatic void h(ref h_t y); y.k = 3; y.m[1] = 41'h5; y.m[2] = '{f0:1, f1:'1}; $display("in %h", y.m[1]); endfunction
 function automatic void h2(inout h_t y); y.m[3] = 41'h6; endfunction
 function automatic void hi(ref i_t y); y.m[1] = 5; endfunction
 h_t g; i_t i; initial begin #101 h(g); $display("%h %h %0d", g.m[1], g.m[2], g.k); h2(g);  $display("%h %h", g.m[1], g.m[3]); hi(i); $display("%0d", i.m[1]); g.m[7] = '{2, '1}; $display("%h", g.m[7]);  end
endmodule
module results; typedef struct packed {logic [8:0] f0; logic [31:0] f1;} s_t; typedef s_t d_t[]; typedef s_t x_t[2];
 function automatic d_t ddr(); ddr = new[2]; ddr[1] = 41'h5; endfunction
 function automatic d_t ddq(); ddq = new[2]; ddq[1] = '{f0:2, f1:'1}; endfunction
  function automatic x_t xr(); xr[1] = '{f0:2, f1:'1}; xr[0] = 41'h7; endfunction
 d_t v; x_t x; initial begin #151 v = ddr(); $display("%0d %h", v.size(), v[1]); v = ddq(); $display("%0d %h", v.size(), v[1]); x = xr();  $display("%h %h", x[0], x[1]);  end
endmodule
module nested; typedef struct packed {logic [8:0] f0; logic [31:0] f1;} s_t;
  function automatic void mm(ref s_t y[int][int]); y[1][2] = 41'h5; y[3][4] = '{'1, 2}; $display("%h", y[1][2]); endfunction
  function automatic void mi(ref int y[int][int]); y[1][2] = 5; endfunction
  s_t r[int][int]; int n[int][int]; initial begin #201 mm(r); $display("%h %h", r[1][2], r[3][4]); mi(n); $display("%0d", n[1][2]); r[5][6] = '{1, '1}; $display("%h", r[5][6]);  end
endmodule
module places; typedef struct {int k; logic [79:0] w; int z; int f[2];} s_t;
 int r[int][string]; int n[$][$][$]; s_t a[int]; s_t b[2][2]; logic [99:0] d[int][3]; bit e[2][]; int cnt; logic [99:0] dd; int rr[int][int];
 function void g(int k); int unused; r[k]["x"] = k; r[k]["y"] = r[k]["x"] + 1; a[k].w = '1;  a[k].f[1] = 9; b[1][0].k = 3;  b[0][1].f[1] = 7; d[k][2] = 100'(k) << 90; e[1] = new[3]; e[1][2] = 1; unused = r[k]["x"]; endfunction
 function automatic int loc(int k); int m[int][int]; int j[2][$]; s_t s[$]; m[k][k] = k; m[k][k] = m[k][k] + 2; j[1].push_back(4); j[1][0] = 8; s.push_back(a[k]); s[0].k = 11;  s[0].f[0] = 13; return m[k][k] + j[1][0] + s[0].k + s[0].f[0]; endfunction
 function automatic void n3(ref int y[$][$][$]); y.push_back('{'{1,2}, '{3}}); y[0][1][0] = 30; y[0][0][1] = 20; endfunction
 function automatic void ar(ref s_t y[int]); y[1].k = 4; y[1].w[79:72] = 8'h12;  endfunction
 task automatic tk(ref int y[int][int], input int k); y[k][7] = 1; #1; y[k][7] = y[k][7] + 1; endtask
 class c; int m[int][int]; function void s(ref int y[int][string]); m[1][2] = 3; y[8]["c"] = 8; endfunction function int g(); return m[1][2]; endfunction endclass c o = new;
 initial begin #251 g(1); g(2); $display("%p", r); $display("%0d %h %0d %0d", a[2].z, a[2].w, a[2].f[1], b[1][0].k); cnt = e[1][2]; foreach (d[i]) if (i == 2) dd = d[i][2]; $display("%0d %0d %h %0d", b[1][0].z, b[0][1].f[1], dd, cnt);
  $display("%0d", loc(5)); n3(n); $display("%p", n); ar(a); $display("%0d %h %0d %0d", a[1].k, a[1].w, a[1].z, a[1].z); o.s(r); tk(rr, 3); $display("%0d", rr[3][7]); $display("%0d %0d", o.g(), r[8]["c"]);  end
endmodule
module t; formals i0(); shapes i1(); members i2(); results i3(); nested i4(); places i5(); initial #1000 $finish; endmodule
