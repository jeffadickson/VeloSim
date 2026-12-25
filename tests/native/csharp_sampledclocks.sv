// Sampled value functions with a clock of their own (16.9.3), checked against registers on that clock.
module sub #(parameter W = 100) (input logic c1, c2, input logic [W-1:0] d, output int ok, output int no);
  logic [W-1:0] r1 = 0, r2 = 0; initial begin ok = 0; no = 0; end
  always @(negedge c2) begin r1 <= d; r2 <= r1; end
  always @(posedge c1) if ($past(d, 2, , @(negedge c2)) === $sampled(r2)) ok++; else no++;
  for (genvar i = 0; i < 2; i++) begin : g
    logic q = 0; always @(posedge c2) q <= d[i];
    always @(posedge c1) if ($past(d[i], , , @(posedge c2)) === $sampled(q) && $changed(d[i], @(posedge c2)) === (d[i] !== q)) ok++; else no++;
  end
endmodule
module t;
  logic a = 0, b = 0; always #5 a = ~a; always #7 b = ~b;
  logic [99:0] w = 1; always @(posedge a) w <= {w[98:0], w[99]} ^ 100'h5; logic signed [7:0] sg = -4; always @(negedge a) sg <= sg + 1;
  int ok1, no1, ok2, no2, p = 0, f = 0; logic en = 0, k = 0; always @(negedge a) en <= w[2]; always @(posedge b) if (en) k <= w[3];
  logic signed [7:0] sh = -4; always @(posedge b) sh <= sg;
  sub #(100) s1(a, b, w, ok1, no1); sub #(100) s2(b, a, ~w, ok2, no2);
  default clocking cb @(posedge b); endclocking
  as: assert property (@(posedge a) $past(w[3], 1, en, @(posedge b)) == k) p++; else f++;
  wire logic cw = $past(w[3], 1, en, @(posedge b)); int c1 = 0, c0 = 0; always @(negedge a) if (cw === k) c1++; else c0++;
  int e1 = 0, e0 = 0; always @(posedge a) if (int'($past(sg, 1, 1, @(cb))) == int'(sh)) e1++; else e0++;
  initial begin #1500 $display("SAMPLED_CLOCKS %0d %0d %0d %0d %0d %0d %0d %0d %0d %0d", ok1, no1, ok2, no2, p, f, c1, c0, e1, e0); $finish; end
endmodule
