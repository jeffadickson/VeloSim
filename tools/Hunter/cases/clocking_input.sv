module t; logic clk=0, genclk=0, a=0, b=1; int n=0;
  always #5 clk=~clk;
  always @(edge clk) genclk = clk;
  clocking cb @(posedge genclk); input #0 a; input #1step b; endclocking
  clocking cc @(posedge clk); input #0 a; input #1step b; endclocking
  always @(posedge genclk) begin a = ~a; b = ~b; end
  always @cb $display("%0t cb a=%b b=%b now %b %b", $time, cb.a, cb.b, a, b);
  always @cc $display("%0t cc a=%b b=%b now %b %b", $time, cc.a, cc.b, a, b);
  initial #32 $finish;
endmodule
