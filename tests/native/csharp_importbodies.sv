// Imports inside the functions of packages, interfaces, classes and generate blocks, and in functions that give a constant.
package p; parameter int W = 12; typedef logic [W-1:0] v_t; typedef enum logic [2:0] {IDLE = 3, RUN = 5} e_t; parameter K = 9; endpackage
package u; function automatic int uf(int x); import p::*; logic [W-1:0] l; l = '1; return l + K; endfunction endpackage
interface ib; function automatic int fi(int x); import p::*; v_t l; l = '1; return l + x; endfunction logic [3:0] w; task ti(); import p::*; v_t l; l = K; w = l; endtask endinterface
class cc; function int m(); import p::*; logic [W-1:0] l; e_t e; l = '1; e = RUN; return l + e; endfunction task mt(); import p::W; int a [W]; $display("%0d %0d", $size(a), $bits(a)); endtask endclass
module sub #(parameter N = 3)(output logic [15:0] y); function automatic int cf(int x); import p::*; logic [W-1:0] l; l = '1; l = l - x; return l; endfunction localparam C = cf(5); logic [cf(4085)-1:0] z; assign y = C + $bits(z) * 'h1000; endmodule
module t; import u::*; logic [15:0] y; cc c = new; ib i(); virtual ib v = i; sub s(y); genvar gi; for (gi = 0; gi < 2; gi++) begin : g function automatic int gf(); import p::*; logic [W+gi-1:0] l; l = '1; return l; endfunction end
 function automatic int shadow(int x); import p::*; int W = 3; return W + K; endfunction
 function automatic int arg(input int W); import p::*; return W + K; endfunction
 function automatic int cas(int x); import p::*; case (x) IDLE: return 1; RUN: return 2; K: return 3; endcase return 0; endfunction
 initial begin #1 $display("%0d %0d %0d", uf(0), i.fi(1), v.fi(2)); i.ti(); $display("%0d", i.w); $display("%0d", c.m()); c.mt(); $display("%h %0d %0d", y, g[0].gf(), g[1].gf()); $display("%0d %0d %0d %0d %0d", shadow(0), arg(1), cas(3), cas(5), cas(9)); $finish; end
endmodule
