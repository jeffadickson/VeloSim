interface ifc; logic [7:0] m[0:3]; int k[2]; logic [7:0] g[2][2]; int z[$]; initial begin foreach (m[i]) m[i] = 10 + i;  end endinterface
class D; virtual ifc v; int idx[4]; int q[$]; function int rd(int i); return v.m[idx[i]]; endfunction endclass
module t; ifc a(), b(); D db; virtual ifc vv[2]; int idx[4]; int s; int qq[$];
 initial begin #1; db = new; db.v = b; vv[0] = a; vv[1] = b; idx = '{3, 2, 1, 0}; db.idx = idx; b.m[3] = 99; b.m[1] = 55; qq = '{1};
 $display("%0d %0d %0d", vv[1].m[idx[0]], db.rd(0), vv[1].m[a.m[0] - 9]); vv[1].m[idx[1]] = 77; $display("%0d %0d", a.m[2], b.m[2]);
 vv[1].g[idx[3]][idx[2]] = 3; $display("%p %p", a.g, b.g); vv[1].m[qq[0]] = idx[0]; $display("%p %p", a.m, b.m);  $display("%0d", s);
 vv[1].m = '{1,2,3,4}; $display("%p %p", a.m, b.m); vv[0].m = vv[1].m; $display("%p %0d", a.m, vv[0].m == vv[1].m);
 vv[1].m[2] += 4; vv[1].m[3]++; $display("%p %p", a.m, b.m); s = vv[1].m.sum(); $display("%0d", s); vv[1].m[1][3:0] = 4'hf; $display("%p %p", a.m, b.m); $finish; end
endmodule
