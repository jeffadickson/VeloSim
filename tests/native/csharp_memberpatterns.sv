interface bus; typedef struct packed {logic [5:0] hi; logic [9:0] lo;} h_t; h_t f [2]; h_t [1:0] p; endinterface
module t;
  typedef struct packed {logic [5:0] hi; logic [9:0] lo;} h1_t;
  bus b();
  virtual bus v = b;
  class C; h1_t f [2]; h1_t e [1:0][2]; h1_t [1:0] p; h1_t r [2][$]; static h1_t s[2];
   function new(int f, int p); this.f = '{'{hi:9'd119, lo:13'sh1000}, 1}; this.p = '{'{hi:9'd119, lo:13'sh1000}, 1}; this.e = '{'{'{9'd119, 13'sh1000}, 1}, '{2, '{hi:9'd119, lo:13'sh1000}}}; this.s = '{2, '{hi:9'd119, lo:13'sh1000}}; endfunction
   endclass
  class D; C c; rand h1_t k[3]; function new(); c = new(1, 2); this.k = '{default:'{hi:9'd119, lo:13'sh1000}}; endfunction
   function void go(); c.f = '{3, '{hi:9'd119, lo:13'sh1000}}; this.c.p = '{3, '{hi:9'd119, lo:13'sh1000}}; endfunction endclass
  C o = new(1, 2); D d = new;
  typedef struct {h1_t f [2]; h1_t [1:0] p; int x;} u_t; u_t u;
  initial begin
    #1 $display("%h %h %h %h %h %h %h", o.f[0], o.f[1], o.p, o.e[1][0], o.e[1][1], o.e[0][0], o.e[0][1]);
    $display("%h %h %h %h", d.k[2], d.c.f[0], C::s[0], C::s[1]); d.go(); $display("%h %h %h", d.c.f[1], d.c.f[0], d.c.p);
    o.f = '{7, '{hi:9'd119, lo:13'sh1000}}; o.p = '{7, '{hi:9'd119, lo:13'sh1000}}; o.e[1] = '{7, '{hi:9'd119, lo:13'sh1000}}; $display("%h %h %h %h %h", o.f[0], o.f[1], o.p, o.e[1][0], o.e[1][1]);
    b.f = '{7, '{hi:9'd119, lo:13'sh1000}}; b.p = '{7, '{hi:9'd119, lo:13'sh1000}}; $display("%h %h %h", b.f[0], b.f[1], b.p);
    v.f = '{'{hi:9'd119, lo:13'sh1000}, 5}; v.p = '{'{hi:9'd119, lo:13'sh1000}, 5}; $display("%h %h %h", b.f[0], b.f[1], b.p);
    u.f = '{7, '{hi:9'd119, lo:13'sh1000}}; u.p = '{7, '{hi:9'd119, lo:13'sh1000}}; $display("%h %h %h", u.f[0], u.f[1], u.p);
    u = '{'{'{hi:9'd119, lo:13'sh1000}, 5}, '{5, '{hi:9'd119, lo:13'sh1000}}, 1}; $display("%h %h %h", u.f[0], u.f[1], u.p);
    b.f <= '{'{hi:9'd119, lo:13'sh1000}, 9}; #1 $display("%h %h", b.f[0], b.f[1]);
    $finish; end
endmodule
