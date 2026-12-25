// Assertions on clocks that the design makes: the clock ticks after other updates of the same time step, and the
// property still takes its values from the start of the step (IEEE 1800-2017 16.5.1).
module m(input logic clk);
  logic half = 0, quarter = 0, en = 0, seen = 0;
  logic [3:0] c = 0, fast = 0, slow = 0;
  logic [79:0] wide = 0;
  always_ff @(posedge clk) begin half <= ~half; fast <= fast + 1; wide <= {20{fast}}; end
  always_ff @(posedge half) begin quarter <= ~quarter; c <= c + 1; end
  always_ff @(posedge quarter) slow <= slow + 1;
  always_ff @(negedge clk) en <= fast[1];
  wire gated = clk & en;
  wire [3:0] sum = c + slow;
  a_quarter: assert property (@(posedge quarter) c != 2) else $display("%m %0t %0d %0d", $time, $sampled(c), c);
  a_half: assert property (@(posedge half) fast != 4) else $display("%m %0t %0d %0d", $time, $sampled(fast), fast);
  a_sum: assert property (@(posedge quarter) sum < 8) else $display("%m %0t %0d %0d", $time, $sampled(sum), sum);
  a_past: assert property (@(negedge quarter) fast == $past(fast) + 4'd4) else $display("%m %0t %0d", $time, $sampled(fast));
  a_next: assert property (@(posedge half) c[0] |=> !c[0]) else $display("%m %0t", $time);
  a_wide: assert property (@(posedge quarter) wide[79:76] == 4'(fast - 1)) else $display("%m %0t %h", $time, $sampled(wide));
  a_gated: assert property (@(posedge gated) fast != 7) else $display("%m %0t %0d", $time, $sampled(fast));
  a_clk: assert property (@(posedge clk) fast != 9) else begin : note $display("%m %0t %0d %0d", $time, $sampled(fast), fast); end
  c_half: cover property (@(posedge half) c == 3) $display("%m %0t", $time);
endmodule
module t;
  logic clk = 0;
  always #5 clk = ~clk;
  m u(clk);
  initial #130 $finish;
endmodule
