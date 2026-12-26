module t; logic clk=0; logic [99:0] w = 1; logic [7:0] m[4]; real r = 1.5; string s="a"; logic [31:0] p = 1;
  typedef enum {A,B,C} e_t; e_t e = A; typedef struct packed {logic [3:0] a; logic [3:0] b;} st_t; st_t st = 8'h12;
  typedef struct {int x; int y;} us_t; us_t us;
  always #5 clk=~clk;
  clocking cb @(posedge clk); input w, m, r, s, e, st, us; input lo = p[7:0]; input #2 hi = p[15:8]; endclocking
  always @(posedge clk) begin w <= w + 1; m[1] <= m[1] + 1; r <= r + 1; s <= {s,"b"}; p <= p + 257; e <= e.next; st.a <= st.a + 1; us.x <= us.x + 1; end
  initial begin m[1] = 0; us.x = 0; end
  always @cb $display("%0t %0d %0d %f %s", $time, cb.w, cb.m[1], cb.r, cb.s);
  initial #32 $finish;
endmodule
