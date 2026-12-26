interface ifc; logic [7:0] g[2][3]; logic [7:0] h[0:1][3:0]; logic [3:0][7:0] pk; logic [1:0][7:0] pa[2]; endinterface
class D; virtual ifc v; int i, j; task go(); v.g[i][j] = 9; v.h[1][j] <= v.g[i][j] + 1; endtask function int rd(); return v.g[1][j]; endfunction endclass
module t; ifc a(), b(); virtual ifc vv[2]; virtual ifc w; int p = 1, q = 2; D d;
 initial begin vv[0] = a; vv[1] = b; w = b; for (int i=0;i<2;i++) for (int j=0;j<3;j++) begin a.g[i][j] = 0; b.g[i][j] = 0; end for (int i=0;i<2;i++) for (int j=0;j<4;j++) begin a.h[i][j] = 0; b.h[i][j] = 0; end a.pk = 0; b.pk = 0; b.pa[0] = 0; b.pa[1] = 0;
 vv[1].g[p][q] = 3; w.g[0][1] = 4; $display("%p %p", a.g, b.g); $display("%0d %0d %0d", vv[1].g[p][q], w.g[0][1], w.g[p][p]);
 a.g[p][0] = 6; $display("%p %0d", a.g, a.g[p][0]); w.h[p][3] = 5; w.h[p][q] <= 8; #1 $display("%p %p", a.h, b.h);
 #1;
 d = new; d.v = b; d.i = 1; d.j = 1; d.go(); #1 $display("%p %p %0d", b.g, b.h, d.rd()); $finish; end
endmodule
