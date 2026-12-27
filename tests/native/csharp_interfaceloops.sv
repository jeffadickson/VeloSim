// foreach over arrays that a path names: of interfaces, virtual interfaces, objects, structures and other modules.
interface it_fe; int x[2][3]; logic [3:0][7:0] p; int q[$]; int m[string]; byte d[]; int y[4:1]; string s; logic [1:0][3:0] r[2]; endinterface
class c_fe; int x[2][3]; int m[int]; int q[$]; string s; endclass
module sub_fe; int z[2][3]; int q[$]; endmodule
module t_fe; it_fe i(); sub_fe u(); virtual it_fe v; c_fe o; int n; initial #0 begin v = i; o = new; i.q = '{4, 5}; i.m["a"] = 1; i.m["b"] = 2; i.d = '{7, 8, 9}; i.p = 32'h01020304; i.s = "hey"; o.s = "yo"; i.r = '{8'h12, 8'h34}; o.m[5] = 6; o.q = '{1}; u.q = '{3, 3};
 foreach (i.x[a, b]) i.x[a][b] = a * 10 + b; foreach (i.x[a, b]) $write("%0d ", i.x[a][b]); $display;
 foreach (v.x[a, b]) $write("%0d ", v.x[a][b]); $display; foreach (v.x[a]) foreach (v.x[a][b]) $write("%0d ", v.x[a][b]); $display;
 foreach (i.x[, b]) $write("%0d ", b); $display; foreach (i.p[a]) $write("%0d:%h ", a, i.p[a]); $display; foreach (i.p[a, b]) n += i.p[a][b] * a; $display("%0d", n);
 foreach (i.q[k]) $write("%0d ", i.q[k]); $display; foreach (i.m[k]) $write("%s %0d ", k, i.m[k]); $display; foreach (i.d[k]) $write("%0d ", i.d[k]); $display; foreach (i.y[k]) $write("%0d ", k); $display; foreach (i.s[k]) $write("%c", i.s[k]); $display;
 foreach (i.r[a, b]) $write("%0d %0d %h,", a, b, i.r[a][b]); $display; foreach (i.r[a, b, e]) $write("%b", i.r[a][b][e]); $display;
 foreach (v.q[k]) $write("%0d ", v.q[k]); $display; foreach (v.d[k]) $write("%0d ", v.d[k]); $display; foreach (v.y[k]) $write("%0d ", k); $display; foreach (v.s[k]) $write("%c", v.s[k]); $display; foreach (v.p[a, b]) n += v.p[a][b]; $display("%0d", n);
 foreach (o.x[a, b]) o.x[a][b] = a + b; foreach (o.x[a, b]) $write("%0d ", o.x[a][b]); $display; foreach (o.m[k]) $write("%0d ", k); foreach (o.q[k]) $write("%0d ", k); foreach (o.s[k]) $write("%c", o.s[k]); $display;
 foreach (u.z[a, b]) u.z[a][b] = a; foreach (u.z[a, b]) $write("%0d ", u.z[a][b]); foreach (u.q[k]) $write("%0d ", k); $display; end endmodule
class d_fl; virtual it_fl v; int n; function void go(); n = 0;
 foreach (v.y[k]) n += k; $write("%0d ", n); foreach (v.q[k]) $write("%0d ", v.q[k]); foreach (v.d[k]) $write("%0d ", v.d[k]); foreach (v.s[k]) $write("%c", v.s[k]); foreach (v.m[k]) $write("%s", k); $display;
 foreach (v.x[a, b]) v.x[a][b] = a * b + 1; foreach (v.x[a, b]) $write("%0d ", v.x[a][b]); foreach (v.p[a, b]) $write("%0d", v.p[a][b]); foreach (v.p[a]) $write("%0h ", v.p[a]); foreach (v.r[a, b]) $write("%h", v.r[a][b]); $display; foreach (v.e[b]) $write("%b", v.e[b]); $display; endfunction endclass
interface it_fl; int x[2][3]; logic [3:0][7:0] p; int q[$]; int m[string]; byte d[]; int y[4:1]; string s; logic [1:0][3:0] r[2]; shortint e; endinterface
module t_fl; it_fl i(); d_fl o; initial #20 begin o = new; o.v = i; i.q = '{4, 5}; i.m["a"] = 1; i.m["b"] = 2; i.d = '{7, 8, 9}; i.p = 32'h01020304; i.s = "hey"; i.r = '{8'h12, 8'h34}; i.e = 16'h1234; o.go(); foreach (i.e[b]) $write("%b", i.e[b]); $display; end endmodule
module t; t_fe fe(); t_fl fl(); initial #40 $finish; endmodule
