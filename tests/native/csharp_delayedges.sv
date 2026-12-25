// Blocks that wait after a clock edge, beside tasks that wait for the same clock. Edges during the delay are missed.
module t;
  bit clk = 0, go = 0;
  int n = 0, m = 0, k = 0;
  always #10 clk = ~clk;
  task ticks(); repeat (2) @(posedge clk); endtask
  always @(posedge clk) begin #25 n++; $display("n %0d %0t", n, $time); end
  always_ff @(posedge clk) #1 m <= n;
  always @(negedge clk iff go) begin k <= #3 k + 1; #1; $display("k %0d %0t", k, $time); end
  initial begin
    ticks(); go = 1; ticks(); ticks();
    #3 $display("%0d %0d %0d", n, m, k);
    $finish;
  end
endmodule
