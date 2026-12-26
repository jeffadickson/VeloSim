// Elements, bits and fields of variables that are named through a clocking block have the variables' dimensions
// (IEEE 1800-2023 14.8): in stores and in reads, through instances, virtual interfaces and class properties.
// The expected output is that of Verilator 5.050.
interface bus(input logic clk); logic [7:0] w = 0; logic [7:0] m[4]; struct packed {logic [3:0] a; logic [3:0] b;} s = 0; logic [2:0][3:0] p = 0; logic [7:0] d[2][3];
 clocking cb @(posedge clk); output #0 w, m, s, p, d; endclocking endinterface
interface sampled_bus(input logic clk); logic [7:0] v = 0; logic [2:0][3:0] p = 0; logic [7:0] a[4]; logic [7:0] d[2][3]; struct packed { logic [3:0] h, l; } s = 0;
 clocking cb @(posedge clk); input v, p, s; input #0 a, d; endclocking endinterface
module driven_through_interfaces; logic clk = 0; bus i(clk); bus j(clk); virtual bus v; int k = 0;
 class H; virtual bus b; int n = 2; function void f(input int x); b.cb.m[n] <= 8'(x); b.cb.m[n - 1][3:0] <= 4'(x); b.cb.w[x % 8] <= 1; endfunction endclass H h = new;
 initial begin foreach (i.m[x]) begin i.m[x] = 0; j.m[x] = 0; end for (int x = 0; x < 2; x++) for (int y = 0; y < 3; y++) begin i.d[x][y] = 0; j.d[x][y] = 0; end
  v = j; h.b = i; #12 v.cb.w[3:2] <= 3; v.cb.w[k +: 2] <= 2; v.cb.s.b <= 5; v.cb.p[1] <= 9; v.cb.p[2][k] <= 1; v.cb.d[1][k + 1] <= 8'h77; h.f(21); k = 1; v = i;
  #10 v.cb.w[7:6] <= 3; v.cb.s.a <= 7; v.cb.d[k][k] <= 8'h11; h.n = 3; h.b = j; h.f(9); end
 always #5 clk = ~clk;
 always @(clk) #1 $display("%0t %h %p %h %h %p | %h %p %h %h %p", $time, i.w, i.m, i.s, i.p, i.d, j.w, j.m, j.s, j.p, j.d);
endmodule
module driven; logic clk = 0; logic [2:0][3:0] p = 0; logic [7:0] d[2][3]; int k = 0; logic [2:0][3:0] q = 0; logic [2:0][3:0] r[2]; logic [7:4] u = 0;
 clocking cb @(posedge clk); output #0 p, d, r, u; inout q; endclocking
 initial begin foreach (d[x, y]) d[x][y] = 0; r[0] = 0; r[1] = 0; #12 cb.p[1] <= 9; cb.p[2][k] <= 1; cb.d[1][k + 1] <= 8'h77; cb.d[k][2][5:4] <= 3; cb.q[k + 1][2:1] <= 3; cb.r[1][2] <= 6; cb.r[k][1][0] <= 1; cb.u[k + 5] <= 1; #10 $display("%b", cb.q[1]); end
 always #5 clk = ~clk;
 always @(clk) #2 $display("%0t %h %p %h %p %b", $time, p, d, q, r, u);
endmodule
module read; logic clk = 0; sampled_bus i(clk); virtual sampled_bus b = i; int k = 1;
 class C; virtual sampled_bus x; function void show(int k); $display("C %b %b %h %h %h", x.cb.v[k], x.cb.v[3:0], x.cb.p[k], x.cb.a[k], x.cb.d[1][k + 1]); endfunction endclass C c = new;
 logic [7:0] v = 0; logic [2:0][3:0] p = 0; logic [7:0] a[4]; struct packed { logic [3:0] h, l; } s = 0;
 clocking cb @(posedge clk); input v, p, s, a; endclocking
 always #5 clk = ~clk;
 initial begin c.x = i; for (int x = 0; x < 4; x++) begin i.a[x] = 0; a[x] = 0; end for (int x = 0; x < 2; x++) for (int y = 0; y < 3; y++) i.d[x][y] = 0;
  repeat (3) begin @(negedge clk); i.v = i.v + 8'h5b; i.p = i.p + 12'h3a7; i.s = i.s + 8'h2d; i.a[1] = i.v; i.a[2] = i.v + 1; i.d[1][2] = i.v; i.d[0][1] = 3; v = i.v; p = i.p; s = i.s; a[1] = v; a[k] = v; 
   #3; $display("L %b %b %b %h %b %h %h %h %h", cb.v[1], cb.v[k], cb.v[6:3], cb.p[1], cb.p[k][2], cb.s.h, cb.s.l[1:0], cb.a[1], cb.a[k][3:0]);
   $display("I %b %b %b %h %b %h %h %h %h %h", i.cb.v[1], i.cb.v[k], i.cb.v[6:3], i.cb.p[1], i.cb.p[k][2], i.cb.s.h, i.cb.s.l[1:0], i.cb.a[1], i.cb.a[k][3:0], i.cb.d[k][k + 1]);
   $display("V %b %b %b %h %b %h %h %h %h", b.cb.v[1], b.cb.v[k], b.cb.v[6:3], b.cb.p[1], b.cb.p[k][2], b.cb.s.h, b.cb.a[1], b.cb.a[k][3:0], b.cb.d[k][k + 1]); c.show(k); end end
endmodule
module t;
 driven_through_interfaces a();
 driven b();
 read c();
 initial #38 $finish;
endmodule
