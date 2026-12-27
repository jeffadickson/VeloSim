// Start values and keyed patterns for arrays of queues and maps of arrays
module m1; class c; int q[$][2] = '{'{4, 5}, '{6, 7}}; endclass c o; initial begin o = new; $display("%0d %p", o.q[1][0], o.q); end
endmodule
module m2; class c; int q[2][$] = '{'{4, 5}, '{6}}; endclass c o; initial begin o = new; $display("%0d %p", o.q[1][0], o.q); end
endmodule
module m3; class c; int m[string][2] = '{"a": '{4, 5}, "b": '{6, 7}}; endclass c o; initial begin o = new; $display("%0d %p", o.m["b"][0], o.m); end
endmodule
module m4; int m[string][2] = '{"a": '{4, 5}, "b": '{6, 7}}; initial $display("%0d %p", m["b"][0], m);
endmodule
module m5; int m[string][$]; initial begin m = '{"a": '{4, 5}, "b": '{6}}; $display("%0d %p", m["b"][0], m); end
endmodule
module m6; function automatic int f(); static int m[int] = '{1: 5}; m[1]++; return m[1]; endfunction initial begin void'(f()); $display("%0d", f()); end
endmodule
module m7; class c; rand int q[$][2] = '{'{4, 5}, '{6, 7}}; endclass c o; initial begin o = new; void'(o.randomize()); $display("%0d", o.q[1][0] == 6); end
endmodule
module m8; int m[int][3:0] = '{5: '{1, 2, 3, 4}, default: '{default: 9}}; initial begin m[7][1] = 3; $display("%0d %0d %p %0d %0d", m[5][3], m[6][0], m, m.size(), m[7][2]); foreach (m[i, j]) $write(" %0d:%0d=%0d", i, j, m[i][j]); $display; m = '{1: '{4{2}}}; $display("%p", m); end
endmodule
module m9; class c; int m[string][$] = '{"a": '{1, 2}, "b": '{}}; endclass c o; initial begin o = new; o.m["b"].push_back(3); $display("%p", o.m); end
endmodule
module m10; typedef int row_t[2]; row_t m[string]; row_t r; initial begin m = '{"a": '{1, 2}, "b": '{3, 4}}; r = m["b"]; $display("%p %p", m, r); m["a"] = r; m["a"][0]++; $display("%p %0d", m, m.exists("b")); end
endmodule
module t; m1 i1(); m2 i2(); m3 i3(); m4 i4(); m5 i5(); m6 i6(); m7 i7(); m8 i8(); m9 i9(); m10 i10();
  initial #20 $finish;
endmodule
