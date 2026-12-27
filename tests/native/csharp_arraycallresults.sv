// Methods on rows, arrays that functions return, elements of search results, and maps that start as a copy
module m1; int a[2][4] = '{'{4, 2, 9, 1}, '{7, 3, 5, 6}}; initial begin a[0].sort(); $display("%p", a); a[1].reverse(); $display("%p", a); a[1].rsort(x) with (x % 4); $display("%p", a); end
endmodule
module m2; typedef real r3[3]; function automatic r3 f(real k); r3 o; foreach (o[i]) o[i] = k * i; return o; endfunction r3 x; initial begin x = f(1.5); $display("%p", x); $display("%f", f(2.0)[2]); end
endmodule
module m3; typedef real r3[3]; function automatic r3 f(real k); return '{k, k + 1, k + 2}; endfunction r3 x = f(0.5); initial begin $display("%p", x); foreach (x[i]) $write(" %f", x[i]); $display; end
endmodule
module m4; typedef string s2[2]; function automatic s2 f(string k); return '{k, {k, "b"}}; endfunction s2 x; initial begin x = f("a"); $display("%p %s", x, f("z")[1]); end
endmodule
module m5; typedef int i2[2]; function automatic i2 f(bit c); return c ? '{1, 2} : '{3, 4}; endfunction i2 x; initial begin x = f(1); $display("%p", x); x = f(0); $display("%p", x); end
endmodule
module m6; int m[string] = '{"a": 1, "b": 2}; int n[string] = m; initial begin n["c"] = 3; $display("%p %p", m, n); end
endmodule
module m7; typedef enum {A, B, C} e; e q[$] = '{B, C, A}; initial begin $display("%s", q.max()[0].name()); end
endmodule
module m8; typedef real rq[$]; function automatic rq f(real k); rq o; repeat (3) o.push_back(k * o.size()); return o; endfunction real y; initial begin $display("%f", f(2.0)[2]); y = f(1.5)[1] + 1; $display("%f", y); end
endmodule
module m9; typedef string sq[$]; function automatic sq f(string k); return '{k, {k, "b"}}; endfunction string s; initial begin s = f("z")[1]; $display("%s %s %0d", f("z")[1], s, f("abc")[1].len()); if (f("q")[0] == "q") $display("eq"); end
endmodule
module m10; typedef string sq[2]; function automatic sq f(string k); return '{k, {k, "b"}}; endfunction string s; initial begin s = f("z")[1]; $display("%s %s %0d", f("z")[1], s, f("abc")[1].len()); if (f("q")[0] == "q") $display("eq"); end
endmodule
module m11; typedef real r3[3]; function automatic r3 f(real k); return '{k, k + 1, k + 2}; endfunction real y; initial begin y = f(1.5)[1] + 1; $display("%f %f", y, f(y)[0] * 2); $display("%0d", $rtoi(f(2.7)[0])); end
endmodule
module m12; typedef int q_t[$]; function automatic q_t f(int k); return '{k, k * 2}; endfunction initial begin $display("%0d %0d", f(4)[1], f(4)[0] + 1); end
endmodule
module m13; typedef int d_t[]; function automatic d_t f(int k); return '{k, k * 2}; endfunction int y; initial begin y = f(4)[1]; $display("%0d %0d", y, f(4)[0] + 1); end
endmodule
module m14; bit clk; int a[2][3] = '{'{3, 1, 2}, '{9, 7, 8}}; int m; always_comb m = a[1][0]; initial begin #1 a[1].sort(); #1 $display("%0d %p", m, a); a[1].reverse(); #1 $display("%0d", m); end
endmodule
module m15; typedef enum {A, B, C} e; e q[$] = '{B, C, A}; e r[$]; string s; initial begin s = q.max()[0].name(); $display("%s %0d", s, q.min()[0]); end
endmodule
module m16; typedef enum {A, B, C} e; typedef e eq[$]; function automatic eq f(); return '{B, C}; endfunction string s; initial begin s = f()[1].name(); $display("%s", s); end
endmodule
module m17; int q[$] = '{5, 9, 2}; initial begin $display("%0d %0d %0d", q.max()[0], q.min()[0], q.find(x) with (x > 4)[1]); $display("%0d", q.max()[0] + q.min()[0]); end
endmodule
module m18; string q[$] = '{"b", "zz", "a"}; string s; initial begin s = q.max()[0]; $display("%s %s %0d", s, q.min()[0], q.max()[0].len()); end
endmodule
module m19; int m[string][$] = '{"a": '{1, 2}}; int n[string][$] = m; initial begin n["c"].push_back(3); $display("%p %p", m, n); end
endmodule
module m20; class c; static int m[int] = '{1: 5}; int k[int] = m; endclass c o; function automatic int f(); static int a[int] = '{2: 7}; static int b[int] = a; b[2]++; return b[2]; endfunction initial begin o = new; o.k[3] = 1; $display("%p %p", o.k, c::m); void'(f()); $display("%0d", f()); end
endmodule
module t; m1 i1(); m2 i2(); m3 i3(); m4 i4(); m5 i5(); m6 i6(); m7 i7(); m8 i8(); m9 i9(); m10 i10(); m11 i11(); m12 i12(); m13 i13(); m14 i14(); m15 i15(); m16 i16(); m17 i17(); m18 i18(); m19 i19(); m20 i20();
  initial #20 $finish;
endmodule
