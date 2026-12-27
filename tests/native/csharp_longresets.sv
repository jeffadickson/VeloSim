// Resets and divided clocks that go through many registers in one time step.
module stage(input logic clk, rst_n, output logic q);
  always_ff @(posedge clk or negedge rst_n) if (!rst_n) q <= 0; else q <= 1;
endmodule

module csharp_longresets;
  localparam N = 40;
  logic clk = 0, rst = 0, tick = 0;
  logic [N:0] r;
  logic [N:0] ripple = 0, copy = 0;
  int falls = 0;
  assign r[0] = rst;
  for (genvar g = 0; g < N; g++) begin : l
    stage u(clk, r[g], r[g + 1]);
    always @(negedge ripple[g]) ripple[g + 1] <= ~ripple[g + 1];
    always @(negedge copy[g]) copy[g + 1] = ~copy[g + 1];
    always @(negedge r[g + 1]) falls <= falls + 1;
  end
  always @(posedge tick) ripple[0] <= ~ripple[0];
  always @(posedge tick) copy[0] = ~copy[0];
  always #5 clk = ~clk;
  always @(negedge r[N]) $display("%0t reset reached the end", $time);
  always @(negedge r[N / 2]) $display("%0t reset reached the middle", $time);
  always @(ripple[N]) $display("%0t ripple %b", $time, ripple[N]);
  always @(copy[N]) $display("%0t copy %b", $time, copy[N]);
  initial begin
    #12 rst = 1;
    #500 $display("%0t %b", $time, r);
    @(negedge clk) rst <= 0;
    #1 $display("%0t %b", $time, r);
    #3 rst = 1;
    #500 @(negedge clk) rst = 0;
    #1 $display("%0t %b %0d", $time, r, falls);
    ripple = '1; ripple[N] = 0;
    copy = '1; copy[N] = 0;
    #1 tick = 1;
    #1 $display("%0t %b %b", $time, ripple, copy);
    #1 $finish;
  end
endmodule
