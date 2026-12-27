// Rows of arrays: methods that read them, nonblocking stores also through objects and virtual interfaces, and records with texts.
module t_rr; int a[2][3]; real r[1:0][3:1]; logic signed [7:0] b[2][3][2]; class c_rr; int p[2][3]; int q[2][$]; endclass typedef struct {string s; int i;} rec_rr; rec_rr e[2][2]; string w[2][2]; c_rr o; int k, x; logic [70:0] h[2][2]; typedef int row_rr[3]; row_rr z[2]; int f[$];
 initial #0 begin o = new; a = '{'{1, 2, 3}, '{4, 5, 6}}; r = '{'{1, 2, 3.5}, '{4, 5, -6}}; b[1][2] = '{-3, 1}; o.p = '{'{1, 7, 3}, '{4, 5, 6}}; o.q[1] = '{3, 4}; e[1] = '{'{"a", 4}, '{"b", 5}}; w[1] = '{"x", "a"}; h[1][0] = 3; h[1][1] = 71'h7f0000000000000000; z = '{'{1, 1, 1}, '{2, 2, 3}};
 $display("%0d %0d %f %0d", a[1].sum(), b[1][2].sum(), r[1].sum(), o.p[1].sum()); k = 0; $display("%0d %0d %0d", a[k].sum() with (item * 2), a[k].size(), z[1].sum()); $display("%p %p", a[1].max(), r[0].min()); $display("%p", a[1].find with (item > 4)); $display("%p", a[1].find_index with (item > 4)); $display("%0d", b[k+1][2].product());
 $display("%0d", e[1].sum() with (item.i)); $display("%p", w[1].min()); $display("%h", h[1].sum()); $display("%0d", o.p[k].sum() with (item * item));  f = a[1].find with (item != 5); $display("%p", f); $display("%0b", a[1].or()); f = o.p[0].max(); $display("%p", f); x = a[5].sum(); $display("%0d", x); if (a[0].and() with (item > 0)) $display("all");
 end endmodule
module t_qr; real q[$]; string w[$], wf[3], wm[int]; shortreal s[2][$]; class c_qr; int v; endclass c_qr o[$]; typedef struct {string s; int i;} rec_qr; rec_qr rr[$]; string ws[2][$];
 initial #20 begin q = '{3, 1.5, -2, 3}; w = '{"b", "aa", "c", "aa"}; wf = '{"x", "yy", "a"}; wm[1] = "q"; wm[3] = "p"; s[1] = '{1.5, 0.25}; ws[0] = '{"k", "l"}; repeat (3) begin o.push_back(new); o[$].v = o.size(); end rr = '{'{"a", 3}, '{"b", 1}};
 $display("%p", q.min()); $display("%p", q.max()); $display("%p", w.min()); $display("%p", wf.max()); $display("%p", wm.min()); w = w.max(); $display("%p", w); w = '{"b", "aa", "c", "aa"};
 $display("%p", q.find with (item > 2)); $display("%0d", w.find with (item == "aa").size()); $display("%p", w.unique()); $display("%0d", q.unique().size()); $display("%p", q.find_index with (item == 3)); $display("%p", rr.find with (item.i == 1)); $display("%p", rr.min with (item.i)); $display("%p", o.find with (item.v > 1)); $display("%p", s[1]); $display("%p", ws[0]); $display("%p", w.find_first with (item != "b"));
 end endmodule
interface ii_nb(input bit clk); int a[2][3]; int v[3]; string s[2][2]; real r[2]; int q[$]; string m[int]; logic [70:0] h[2][2]; endinterface
module t_nb; bit clk; always #5 clk = !clk; class k_nb; int id; function new(int i); id = i; endfunction endclass
 typedef struct {string s; int i;} rec_nb;
 class c_nb; int a[2][3]; int v[3]; string s[2][2]; real r[2][2]; static int z[2][2]; rec_nb e[2][2]; k_nb o[2]; int q[$]; logic [70:0] h[2][2]; c_nb next;
  task put(int i); a[i] <= '{i, i + 1, i + 2}; v <= '{3{i}}; s[i] <= '{"m", "n"}; r[i][0] <= 0.5; e[i] <= '{'{"q", i}, '{"r", 2}}; q <= '{i, i}; z[i] <= '{i, 5}; endtask endclass
 c_nb o, p; ii_nb u(clk); virtual ii_nb w; string x[2][2]; real r[2][2]; int i, n; rec_nb e[2][2]; k_nb ks[2][2]; int g[2][3];
 initial #40 begin o = new; p = o; w = u; o.v <= '{1, 2, 3}; w.v <= '{4, 5, 6}; o.a[1] <= '{7, 8, 9}; w.a[1] <= '{1, 2, 3}; w.s[0] <= '{"a", "b"}; w.r <= '{1.5, 2}; w.q <= '{1, 2}; w.m <= '{1: "one"}; w.h[1] <= '{71'h7f0000000000000001, 2}; o.h[0] <= '{5, 71'h7f0000000000000003}; o.q <= '{4, 5, 6}; x[1] <= '{"y", "z"}; r[0] <= '{1, 2.5}; e[1] <= '{'{"e", 1}, '{"f", 2}}; e[0] <= e[1]; o.s <= '{'{"1", "2"}, '{"3", "4"}}; o.o <= '{null, null}; ks[1] <= '{null, null};
  $display("%p %p %p %p %p %p", o.v, w.v, o.a, w.a, x, e); o = null; #1; o = p; $display("%p %p %p %p", o.v, w.v, o.a, w.a); $display("%p %p %p %p %p %p", w.s, w.r, w.q, w.m, w.h, o.h); $display("%p %p %p %p %p", o.q, x, r, e, o.s);
  o.a[0] <= o.a[1]; o.a[1] <= o.a[0]; w.a[0] <= o.a[1]; g[1] <= w.a[1]; w.v <= g[1]; i = 1; w.a[i] <= '{default: 9}; i = 5; o.a[i] <= '{1, 1, 1}; #1; $display("%p %p %p %p", o.a, w.a, g, w.v);
  o.put(1); $display("%p", o.v); #1; $display("%p %p %p %p %p %p %p", o.a, o.v, o.s, o.r, o.e, o.q, c_nb::z); o.next = new; o.next.a[0] <= '{3, 2, 1}; o.next.v <= o.v; #1; $display("%p %p", o.next.a, o.next.v);
  @(posedge clk); w.a[0] <= '{0, 0, 1}; o.a[0] <= '{0, 0, 2}; @(posedge clk); $display("%p %p %0d", w.a[0], o.a[0], n); end
 always @(u.a[0][2]) n++; always @(posedge clk) if (o != null) $display("%p %p", u.a[0], o.a[0]);
endmodule
module t_rx; typedef struct {string s; int i;} rec_rx; rec_rx e[2][2]; rec_rx z[2]; string w[2][2]; initial #60 begin e[1] = '{'{"a", 4}, '{"b", 5}}; e[0] = e[1]; z = '{'{"c", 4}, '{"d", 5}}; e[1] = z; $display("%p", e); $display("%p", e[0]); end endmodule
module t; t_rr rr(); t_qr qr(); t_nb nb(); t_rx rx(); initial #80 $finish; endmodule
