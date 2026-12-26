// `||` and `inside` with several items behind `|->`, after a sequence with `##`. Verilator 5.050 never reports the first two.
module t;
  logic clk = 0; int n = 0; logic [7:0] k = 0;
  int a = 0, b = 0, c = 0, d = 0, wrong = 0;
  always_ff @(posedge clk) begin n <= n + 1; k <= k + 12; end
  as1: assert property (@(posedge clk) n > 4 ##1 1'b1 |-> (k == 60 || k == 72)) else a = a + 1;
  as2: assert property (@(posedge clk) n > 4 ##1 1'b1 |-> (k inside {8'd60, 8'd72})) else b = b + 1;
  as3: assert property (@(posedge clk) n > 4 ##1 1'b1 |-> ((k inside {8'd60, 8'd72}) != 0)) else c = c + 1;
  as4: assert property (@(posedge clk) n > 5 |-> (k == 60 || k == 72)) else d = d + 1;
  always @(posedge clk) if (n > 5 && !(k == 60 || k == 72)) wrong = wrong + 1;
  initial begin
    repeat (20) begin #5 clk = 1; #5 clk = 0; end
    $display("%0d %0d %0d %0d of %0d", a, b, c, d, wrong);
    $finish;
  end
endmodule
