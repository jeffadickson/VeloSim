// Before the first tick the sampled value functions see the values of the declarations (IEEE 1800-2023 16.9.3).
module pastinitial;
  logic clk = 0, slow = 0, up = 1;
  logic [3:0] a = 9;
  logic [99:0] wide = 100'h5_0000_0000_0000_0001;
  int b = -3, i = 0, wrong = 0;
  always #5 clk = ~clk;
  always #20 slow = ~slow;
  assert property (@(posedge clk) $past(a) == 9 || i > 1) else wrong++;
  assert property (@(posedge clk) !$rose(up)) else wrong++;
  assert property (@(posedge clk) $stable(up)) else wrong++;
  assert property (@(posedge clk) $past(b + 1, 3) == -2) else wrong++;
  always @(posedge clk) begin
    i <= i + 1;
    a <= a + 1;
    if ($past(wide, 2) != wide || $past(b) != -3 || $rose(up) || $past(~a) != ~$past(a) || $past({a, up}, 2) != {$past(a, 2), 1'b1}) wrong++;
    $write("%0d %0d %0d|", $past(a), $past(a, 3), $past(a, 1, 1, @(posedge slow)));
    if (i == 4) begin
      $write("%0d", wrong);
      $finish;
    end
  end
endmodule
