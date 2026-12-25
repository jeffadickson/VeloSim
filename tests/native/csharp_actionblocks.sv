// Statements in the action blocks of assertions: declared variables, and values sampled at the clock tick.
module t;
  bit clk = 0, b = 0, off = 0;
  int n = 0, m = 0;
  logic [99:0] w = 1;
  always #5 clk = ~clk;
  always @(posedge clk) begin n <= n + 1; b <= n[1]; w <= {w[98:0], w[99]}; m <= m + 2; end
  a_var: assert property (@(posedge clk) n != 3) else begin int q; q = 41; $display("var %0d %0t", q + 1, $time); end
  a_past: assert property (@(posedge clk) n % 2 == 0) else begin
    automatic int p = $past(n);
    automatic string s = "";
    for (int i = 0; i < 3; i++) begin automatic int k = i * p; s = {s, $sformatf(" %0d", k)}; end
    $display("past %0d%s %0d %0h %0d", p, s, $past(n, 2), $past(w), $sampled(m) - $past(m));
  end
  a_edge: assert property (@(posedge clk) disable iff (off) n < 0) else
    $display("edge %b%b%b%b %b", $rose(b), $fell(b), $stable(b), $changed(b), $stable(w));
  a_next: assert property (@(posedge clk) n == 1 |=> n == 1) else $display("next %0d %0d", $past(n), $sampled(n));
  c_five: cover property (@(posedge clk) n == 5) begin automatic int z = 2 * $sampled(n); $display("cover %0d", z); end
  always @(posedge clk) a_now: assert (n != 6) else begin int k; k = n; $display("now %0d", k); end
  // The design makes the clock of this one.
  bit half = 0;
  int slow = 0;
  always @(posedge clk) half <= ~half;
  always @(posedge half) slow <= slow + 1;
  a_half: assert property (@(posedge half) slow < 1) else begin int d; d = $sampled(n) - $past(n); $display("half %0d %0d %0d %b", d, $past(n), $past(slow), $changed(w)); end
  // In procedural code the label also names a block.
  always @(posedge clk) a_proc: assert property (n != 2) else begin : say int r; r = $past(n) + 10; $display("proc %0d %m", r); end
  a_until: assert property (@(posedge clk) (n < 4) until (n > 8)) else begin int u; u = $past(n); $display("until %0d %0d", u, $sampled(n)); end
  a_event: assert property (@(posedge clk) s_eventually n > 3) else $display("never");
  initial begin #72 off = 1; #20 $finish; end
endmodule
