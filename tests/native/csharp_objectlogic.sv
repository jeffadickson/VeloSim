// Logic that reads nothing but objects follows their fields and handles. A message in it appears once for each change.
class B; int v = 0; endclass
class C; int v = 0; logic [79:0] w = 0; real r = 0; typedef enum {X, Y, Z} e_t; e_t e = X; struct packed {logic [3:0] a, b;} p = 0; struct {int i; string s;} u; B b; static int st = 0; bit [7:0] m[2][2];
  function new; b = new; endfunction
  function int get(); return v; endfunction
  function void set(int x); v = x; endfunction
  task later(int x); #1 v = x; endtask
endclass
module t;
  C c = new, h, q; int k = 0; int o0; int o1; int o2; int o3; int o4; int o5; int o6; int o7; int o8; int o9; int o10; int o11; int o12; int o13; logic clk = 0;
  always_comb o0 = c.v + 1; assign o1 = c.v * 2; always_comb o2 = int'(c.w[70:64]); always_comb o3 = int'(c.r); always_comb o4 = int'(c.e); always_comb o5 = c.p.b; always_comb o6 = c.u.i; always_comb o7 = c.b.v; assign o8 = C::st; assign o9 = c.st; always_comb o10 = c.v[3:1]; always_comb o11 = h == null ? -1 : h.v; assign o12 = h == null; always_comb o13 = c.m[1][0];
  always_comb $display("shown %0d", c.v); always_comb if (h != null) $display("got %0d", h.get());
  always_comb $display("element %0d", c.m[1][0]); always_comb if (c.v > 5) $display("k %0d %0d", k, c.v);
  always @(posedge clk) begin k <= k + 1; case (k)
   1: c.v = 5; 2: c.w[66] = 1; 3: c.r = 4.0; 4: c.e = C::Z; 5: c.p.b = 7; 6: c.u.i = 8; 7: c.b.v = 9; 8: C::st = 3; 9: h = c; 10: h.v = 77; 11: c.set(55); 12: c.later(33); 13: begin q = new; q.v = 6; c = q; end 14: c.m[1][0] = 9; 15: h.v = 1; 16: c.v++; 17: c.v[2] = 0; 18: h = null; endcase end
  initial begin repeat (22) begin #5 clk = 1; #2 $display("%0d: %0d %0d %0d %0d %0d %0d %0d %0d %0d %0d %0d %0d %0d %0d", k, o0, o1, o2, o3, o4, o5, o6, o7, o8, o9, o10, o11, o12, o13); #3 clk = 0; end $finish; end
endmodule
