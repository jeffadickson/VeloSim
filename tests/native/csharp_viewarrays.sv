// Arrays with several dimensions behind a virtual interface, with elements of 23 to 100 bits, structures, reals and strings:
// reading, storing, parts and members of elements, rows, foreach, ranges that descend or start below 0, modports, and handles
// in objects. Elements of more than 64 bits once read as 0, and stores into them were lost.
package p; typedef struct packed {logic [4:0] a; logic [64:0] b; logic [7:0] c;} s_t; endpackage
interface b; import p::*; logic [79:0] y [2][3]; s_t w [2][3]; logic [23:0] m [2][3]; logic [47:0] l [2][3]; logic [63:0] q [2][3]; logic [99:0] z [2][2][3]; logic [30:0] k [2][2][3]; s_t one [3]; int n [2][2]; real r [2][2]; string s [2][2]; logic [3:0][19:0] pk [2][3]; endinterface
module views; import p::*; b x(); virtual b v = x;
  class c; virtual b h; function logic [79:0] get(int i, j); return h.y[i][j]; endfunction endclass
  c o; int i = 1, j = 2;
  initial begin #1; x.y[1][1] = 80'h1234; x.w[1][1] = '{a:3, b:65'h1_0000_0000_0000_0007, c:8'h9}; x.m[1][2] = 24'habcdef; x.l[0][1] = 48'h123456789abc; x.q[1][0] = 64'hfedcba9876543210;
    x.z[1][0][2] = 100'h5_0000_0000_0000_0001; x.k[0][1][1] = 31'h7654321; x.one[2] = '{1, 2, 3}; x.n[1][0] = 77; x.r[0][1] = 2.5; x.s[1][1] = "hi"; x.pk[1][2] = 80'h11111_22222_33333_44444;
    $display("%h %h %h %h %h", v.y[1][1], v.w[1][1], v.w[1][1].a, v.w[1][1].b, v.w[1][1].c);
    $display("%h %h %h %h %h", v.m[1][2], v.l[0][1], v.q[1][0], v.z[1][0][2], v.k[0][1][1]);
    $display("%h %h %0d %0.1f %s", v.one[2], v.one[2].b, v.n[1][0], v.r[0][1], v.s[1][1]);
    $display("%h %h %h %h", v.y[i][i], v.y[i][1][15:4], v.z[i][i-1][j][3:0], v.y[1][i][12]);
    $display("%h %h %h", v.pk[1][2], v.pk[1][j][2], v.pk[i][2][1][7:0]);
    o = new; o.h = v; $display("%h %h %h", o.get(1, 1), o.h.y[1][1], o.h.w[1][1].b);
    v.w[1][2].c = 8'h77; v.y[0][2] = 80'hffff_0000_0000_0000_1111; v.y[0][2][7:0] = 8'h22; v.w[0][0] = '{a:1, b:'1, c:0}; v.m[0][0] = 24'h13579b; v.l[1][1] = 48'habc; v.q[0][2] = '1; v.z[1][1][1] = 100'habc; v.z[i][1][1][99:92] = 8'h5a; v.k[1][1][j] = 31'h55;
    v.one[1].b = 65'h1_0000_0000_0000_0000; v.n[0][1] = 5; v.r[1][1] = 1.5; v.s[0][0] = "yo"; v.pk[0][1][3] = 20'habcde; o.h.w[0][1].a = 5'h1f; o.h.y[1][2] <= 80'h42; v.y[1][0] <= 80'h99; v.w[1][0].b <= 65'h1_2345_6789_abcd_ef01; v.y[0][i] = 3; v.y[0][i]++; v.y[0][i] += 80'h1_0000_0000_0000_0000;
    #1 $display("%p", x.y); $display("%p", x.w); $display("%p", x.m); $display("%p %p", x.l, x.q); $display("%p", x.z); $display("%p", x.k);
    $display("%p", x.one); $display("%p %p %p", x.n, x.r, x.s); $display("%p", x.pk);  end
endmodule
interface cells(input logic c); logic [79:0] y [2][3]; logic [99:0] z [4:2][-1:1][0:1]; logic [39:0] n [1:3][2]; typedef struct packed {logic [70:0] a; logic [6:0] b;} s_t; s_t s [2][2]; modport mp(input c, output y, inout z); endinterface
class k; virtual cells v; virtual cells.mp m; function new(virtual cells x); v = x; m = x; endfunction
 task run(); int i = 1, j = 7; v.y[1][1] = 80'h1234; m.y[0][2] = '1; v.z[3][-1][1] = 100'habc; v.z[2][1][0][99:90] = '1; v.n[3][1] = 40'h12_3456_789a; v.n[1][0] <= '1;
  v.s[1][1] = '{f(1), '1}; v.s[i][0].b = 5; v.s[0][i].a[70 -: 4] = 4'h9; v.y[i][j] = 80'h77; @(posedge v.c); v.y[i][0] <= 80'h55; #1;
  foreach (v.y[a, d]) $display("%0d %0d %h", a, d, v.y[a][d]); foreach (v.z[a, d, e]) $display("%0d %0d %0d %h", a, d, e, v.z[a][d][e]);
  $display("%p", v.y); $display("%p %p", v.n, v.s); $display("%h %h", v.y[1][1][12 +: 4], v.y[1][1][i+3]); $display("%h", v.z[i+2][-i][i]); v.y[0] = v.y[1]; $display("%p %p", v.y[0], v.y[1]);
  v.y[1] = '{1, '1, 3}; $display("%p", v.y[1]); for (int q = 0; q < 2; q++) v.s[q][q].b += 7'd3; $display("%h %h", v.s[0][0], v.s[1][1]); endtask
 function logic [70:0] f(int q); return 71'(q) << 69; endfunction endclass
module rows; logic c = 0; always #5 c = !c; cells x[2](c); k o[2]; initial begin o[0] = new(x[0]); o[1] = new(x[1]); #101 o[1].run(); o[0].run(); $display("%h %h", x[1].y[1][1], x[0].z[3][-1][1]);  end endmodule
module t; views v(); rows r(); initial #1000 $finish; endmodule
