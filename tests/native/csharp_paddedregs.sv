// Registers of odd sizes. The commit copies those that have a second copy as one block, and must leave the others alone.
module t;
  logic clk = 0;
  always #5 clk = ~clk;
  logic [31:0] a = 1, b = 2;
  logic [7:0] narrow = 3, copy;   // `copy` reads `narrow`, so `narrow` needs a second copy
  logic [7:0] first = 0;         // Nothing else reads these on the clock
  logic [15:0] second = 0;
  logic [129:0] wide = 1, wider;         // Aligned to more than 8 bytes
  int errors = 0;
  always @(posedge clk) begin
    a <= b;
    b <= a + 1;
  end
  always @(posedge clk) narrow <= narrow + 5;
  always @(posedge clk) copy <= narrow;
  always @(posedge clk) wide <= {wide[128:0], wide[129]};
  always @(posedge clk) wider <= wide;
  always @(posedge clk) first <= first + 1;
  always @(posedge clk) second <= second + 3;
  initial begin
    for (int i = 1; i <= 40; i++) begin
      @(negedge clk);
      if (first != 8'(i) || second != 16'(3 * i) || narrow != 8'(3 + 5 * i) || copy != 8'(3 + 5 * (i - 1))) errors++;
      if (wide != (130'd1 << i) || wider != (130'd1 << (i - 1))) errors++;
    end
    $display("PADDED_REGS %0d", errors);
    $finish;
  end
endmodule
