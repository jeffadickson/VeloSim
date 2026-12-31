// Members of the value that a function returns.
package done; int count; endpackage

// Packed and unpacked records, nested ones, class handles and methods
module t_select;
  typedef struct packed { logic [7:0] a; logic [3:0] b; } r_t;
  typedef struct packed { r_t r; logic [3:0] c; } n_t;
  typedef struct { int x; r_t r; } u_t;
  class C; int v=5; r_t p; function C me(); return this; endfunction function r_t rec(int k); r_t z; z.a=k; z.b=k+1; return z; endfunction endclass
  function automatic r_t f(int k); f.a = k; f.b = k+1; endfunction
  function automatic n_t g(int k); g.r = f(k); g.c = 7; endfunction
  function automatic u_t h(int k); h.x = k; h.r = f(k); endfunction
  C c; int n;
  initial begin
    c=new; n=8'h21;
    if (f(n).a !== 8'h21) $display("%%Error 1");
    if (f(3).b !== 4) $display("%%Error 2");
    if (g(n).r.b !== 4'h2) $display("%%Error 3 %h", g(n).r.b);
    if (h(n).x != 33) $display("%%Error 4");
    if (h(n).r.a != 8'h21) $display("%%Error 5");
    if (c.me().v != 5) $display("%%Error 6");
    if (c.rec(9).a != 9) $display("%%Error 7");
    if (c.me().rec(9).b != 10) $display("%%Error 8");
    if (f(n).a[5:4] != 2) $display("%%Error 9");
    done::count++;
  end
endmodule

// Signs, wide members, strings, and one call for each use
module t_signs;
  typedef enum logic [1:0] {A,B,Z=3} en;
  typedef struct packed { logic signed [7:0] a; en e; logic [69:0] w; logic [1:0][3:0] m; } r_t;
  typedef struct { byte x; int y; r_t r; } u_t;
  typedef struct { string s; int v; r_t r; int q[$]; } s_t;
  int calls;
  function automatic r_t f(int k); calls++; f.a = k; f.e = B; f.w = 70'h20_0000_0000_0000_0001; f.m = 8'h5a; endfunction
  function automatic u_t h(int k); calls++; h.x = k; h.y=-k; h.r = f(k); endfunction
  function automatic s_t g(int k); g.s = "abc"; g.v=-k; g.r = f(k); g.q='{1,k}; endfunction
  function automatic r_t f0(int k); f0.a = k; f0.e = B; f0.w=0; f0.m=0; endfunction
  function automatic u_t h0(int k); h0.x = k; h0.y=-k; h0.r = f0(k); endfunction
  function int z(); z = f(-1).a + 1; endfunction
  logic [15:0] o; assign o = f0(n).a; int n; int s;
  int s2; always_comb s2 = h0(n).y;
  function automatic en pick(int k); return g(k).r.e; endfunction
  string text;
  initial begin
    n = -5; #1 calls = 0;
    s = f(-3).a; if (s != -3 || calls != 1) $display("%%Error 1 %0d %0d", s, calls);
    if (h(-7).x != -7 || calls != 3) $display("%%Error 2 %0d", calls);
    if (h(n).r.a >>> 1 != -3 || f(n).a >= 0 || h(200).x != -56) $display("%%Error 3");
    if (f(0).w != 70'h200000000000000001 || h(0).r.w[69:60] != 10'h200 || f(1).m[1] != 5) $display("%%Error 4");
    if (g(4).s != "abc" || g(4).v != -4 || g(n).r.a != -5) $display("%%Error 5");
    if (z() != 0 || h(3).y != -3 || h(n).y != 5 || s2 != 5 || o != 16'hfffb) $display("%%Error 6 %h", o);
    text = $sformatf("%s %p %p %0d %p", f(n).e.name(), f(n).e, h(3).r.e, f(n).e, pick(n));
    if (text != "B B B 1 B") $display("%%Error 7 %s", text);
    if ($bits(f(3).w) != 70) $display("%%Error 8");
    done::count++;
  end
endmodule

module t;
  typedef struct { string text; int x$y; int x_y; int vsEsc_782479; } fields_t;
  fields_t pair;
  class Names;
    int x$y = 35, x_y = 36;
    function int f$x(); return x$y; endfunction
    function int f_x(); return x_y; endfunction
  endclass
  Names obj;
  initial begin
    obj = new;
    pair.x$y = 30; pair.x_y = 31; pair.vsEsc_782479 = 32;
  end
  t_select t_select_i();
  t_signs t_signs_i();
  initial #1000 begin
    if (pair.x$y != 30 || pair.x_y != 31 || pair.vsEsc_782479 != 32) $fatal(1, "field collision");
    if (obj.f$x() != 35 || obj.f_x() != 36) $fatal(1, "method collision");
    if (done::count == 2) $display("CALLMEMBERS_OK");
    else $display("%0d of 2 finished", done::count);
    $finish;
  end
endmodule
