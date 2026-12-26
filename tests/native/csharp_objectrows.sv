interface bus; logic [7:0] a [2][3]; logic [7:0] w [3]; endinterface
module t;
  bus b(), c();
  virtual bus v; logic [3:0] y, z, y2;
  assign y = c.a[1][2][3:0]; assign z = c.w[1][3:0]; always_comb y2 = b.a[0][1][3:0] + c.w[2][3:0];
  typedef struct packed {logic [5:0] hi; logic [9:0] lo;} h_t;
  logic [7:0] d [1:0][2:0], e [3:2][3]; logic [79:0] wd [2][2]; string s [2][2]; real r [2][2]; h_t h [2][2];
  logic [7:0] k [2][2][2];
  class C; h_t h [2][2]; string s [2][2]; C n; logic [7:0] k [2][2][1:0]; static int q [2][2]; endclass
  C o = new; C arr [2]; int i;
  function automatic void set(output logic [7:0] x [3]); x = '{7, 8, 9}; endfunction
  function automatic void bump(ref logic [7:0] x [3]); x[1]++; endfunction
  initial begin
    v = c; v.a[1] = '{1, 2, 3}; v.w = '{4, 5, 6}; #1 $display("%p %p %0d %0d %0d", c.a, v.a[1], y, z, y2);
    b.a[0] = v.a[1]; #1 $display("%p %0d %p", b.a, y2, b.a[0]); v.a[0] = b.a[0]; set(v.a[1]); set(b.a[1]); #1 $display("%p %p %0d", c.a, b.a, y);
    d[1] = '{1, 2, 3}; d[0] = d[1]; d[0][2] = 9; e[3] = d[0]; e[2] = '{default: 4};
    $display("%p %p %p %p %p", d, d[0], e, e[3], d[1]); $display("%b %b %b", d[0] == e[3], d[1] != e[3], e[2] == '{4, 4, 4});
    wd[1] = '{80'h1234_5678_9abc_def0_1234, 5}; s[0] = '{"a", "bc"}; r[1] = '{1.5, 2.5}; h[1] = '{'{hi: 9'd119, lo: 13'sh1000}, 3};
    $display("%p %p %p %p", wd[1], s[0], r[1], h[1]); $display("%b %b", s[0] == s[1], wd[1] == wd[0]);
    o.h[1] = h[1]; o.s[1] = s[0]; o.n = new; o.n.h[0] = o.h[1]; o.n.s[0] = '{"q", {"w", "e"}}; o.k[1] = '{'{1, 2}, '{3, 4}}; o.k[0][1] = o.k[1][0];
    $display("%p %p %p %p", o.h, o.s, o.n.h, o.n.s[0]); $display("%p %p %p", o.k, o.k[1], o.k[1][1]);
    k[1] = '{'{5, 6}, '{7, 8}}; o.k[0] = k[1]; k[0][1] = o.k[0][1]; $display("%p %p", o.k, k);
    i = 1; arr[1] = new; arr[i].h[i] = '{9'd1, 9'd2}; $display("%p", arr[1].h); C::q[1] = '{4, 5}; $display("%p %p", C::q[1], C::q); o.q[0] = C::q[1]; $display("%p", C::q);
    $finish; end
endmodule
