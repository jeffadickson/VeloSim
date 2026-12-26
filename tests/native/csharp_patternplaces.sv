// Patterns take their widths from the target behind virtual interfaces, ports, objects and casts.
typedef struct packed {logic [0:0] f0; logic [3:0][7:0] f1;} s_t_vp;
interface bi_vp #(parameter int N = 30); s_t_vp m = 0, a[2]; struct packed {s_t_vp s; logic [N-1:0] k;} r; typedef struct packed {logic x; logic [N-1:0] y;} p_t_vp; p_t_vp w; logic [3:0][15:0] v; endinterface
package p_vp; class k_vp; virtual bi_vp v; s_t_vp f; s_t_vp g[2]; k_vp n; function void go(); v.m = '{f0:1, f1:8'(3)}; v.a[1] = '{1, 8'(4)}; v.r = '{'{1, 8'h7}, 1'b1}; v.r.s = '{f1:8'h6, f0:1}; v.v = '{1'b1, 2'b10, 3'b11, '1}; f = '{1, 1'b1}; n.f = '{1, 1'b1}; n.g[1] = '{1, 2'b1}; v.w = '{x:1, y:1'b1}; endfunction endclass endpackage
module g_vp (bi_vp b); initial begin #2 b.m = '{f0:1, f1:8'(3)}; b.a[1] = '{1, 8'(4)}; b.r = '{'{1, 8'h7}, 1'b1}; b.r.s = '{f1:8'h6, f0:1}; b.v = '{1'b1, 2'b10, 3'b11, '1}; b.w = '{x:1, y:1'b1}; #0 t_vp.show("port"); end endmodule
module h_vp (interface b); initial begin #3 b.m = '{f0:1, f1:8'(3)}; b.a[1] = '{1, 8'(4)}; b.r = '{'{1, 8'h7}, 1'b1}; b.r.s = '{f1:8'h6, f0:1}; b.v = '{1'b1, 2'b10, 3'b11, '1}; b.w = '{x:1, y:1'b1}; #0 t_vp.show("gen"); end endmodule
module q_vp; s_t_vp m, a[2]; endmodule
module t_vp; import p_vp::*; bi_vp u(); g_vp x(u); h_vp y(u); q_vp z(); virtual bi_vp v = u; k_vp o = new;
 function void show(string s); $display("%s %h %h %h %h %h", s, u.m, u.a[1], u.r, u.v, u.w); u.m = 0; u.a[1] = 0; u.r = 0; u.v = 0; u.w = 0; endfunction
 initial #0 begin u.a[0] = 0; show("0"); o.v = u; o.n = new; #1 o.go(); show("obj"); $display("%h %h %h", o.f, o.n.f, o.n.g[1]); #3
  v.m = '{f0:1, f1:8'(3)}; v.a[1] = '{1, 8'(4)}; v.r = '{'{1, 8'h7}, 1'b1}; v.r.s = '{f1:8'h6, f0:1}; v.v = '{1'b1, 2'b10, 3'b11, '1}; v.w = '{x:1, y:1'b1}; show("virt");
  v.m <= '{f0:1, f1:8'(3)}; v.a[1] <= '{1, 8'(4)}; v.r <= '{'{1, 8'h7}, 1'b1};  v.v <= '{1'b1, 2'b10, 3'b11, '1}; v.w <= '{x:1, y:1'b1}; #1 show("nba");
  o.v.m = '{f0:1, f1:8'(3)}; o.v.a[1] = '{1, 8'(4)}; o.v.r = '{'{1, 8'h7}, 1'b1}; o.v.r.s = '{f1:8'h6, f0:1}; o.v.v = '{1'b1, 2'b10, 3'b11, '1}; o.v.w = '{x:1, y:1'b1}; o.n.g[0] = '{1, 3'b1}; show("ov"); $display("%h", o.n.g[0]);
  z.m = '{f0:1, f1:8'(3)}; z.a[1] = '{1, 8'(4)}; $display("%h %h", z.m, z.a[1]);
  if (z.m == s_t_vp'('{1, 8'(3)})) $display("eq"); u.m = '{f0:1, f1:8'(3)}; u.a[1] = '{1, 8'(4)}; u.r = '{'{1, 8'h7}, 1'b1}; u.r.s = '{f1:8'h6, f0:1}; u.v = '{1'b1, 2'b10, 3'b11, '1}; u.w = '{x:1, y:1'b1}; show("inst"); end endmodule
typedef struct packed {logic [0:0] f0; logic [31:0] f1;} s_t_ct; typedef struct {int a; byte b;} u_t_ct; typedef logic [1:0][7:0] v_t_ct; typedef union packed {s_t_ct s; logic [32:0] w;} n_t_ct; typedef int q_t_ct[$];
module t_ct; int k = 5; localparam s_t_ct P = s_t_ct'('{1, 8'(3)}); localparam v_t_ct V = v_t_ct'('{1'b1, 4'h2}); s_t_ct m; u_t_ct u; q_t_ct q; initial #20 begin m = s_t_ct'('{1, 8'(k)}); $display("%h %h %h", m, P, V); m = s_t_ct'('{f1:8'(k), f0:1}); $display("%h", m); $display("%h", v_t_ct'('{4'(k), 2'(k)}));
 u = u_t_ct'('{k, 3}); $display("%0d %0d", u.a, u.b); if (m == s_t_ct'('{1, 8'(k)})) $display("eq"); q = q_t_ct'('{k, 6}); $display("%p", q); end endmodule
module t; t_vp vp(); t_ct ct(); initial #40 $finish; endmodule
