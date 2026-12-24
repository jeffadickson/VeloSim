// Generated with -fno-inline, which moves each process into a function of its own.
module flop(input logic clk, input logic [7:0] d, output logic [7:0] q);
  always_ff @(posedge clk) begin
    q[3:0] <= d[3:0] + 1;
    q[7:4] <= d[7:4];
  end
endmodule

module pair;
  logic [9:0] x; // Nothing else drives or reads it but the testbench
endmodule

module t;
  logic clk = 0;
  always #5 clk = ~clk;
  logic [7:0] a = 8'h1f, b, c, last;
  flop first(.clk, .d(a), .q(b));
  flop second(.clk, .d(b), .q(c));
  always begin
    @(posedge clk); // Waiting inside the block makes it a coroutine, as in most testbenches
    last <= c;
  end
  pair low();
  pair high();
  always @(posedge clk) begin
    low.x[3:0] <= ~a[3:0];
    high.x[7:0] <= ~a;
  end
  initial begin
    @(negedge clk);
    if (b != 8'h10 || low.x[3:0] != 4'h0 || high.x[7:0] != 8'he0) $stop;
    a = 8'h22;
    @(negedge clk);
    if (b != 8'h23 || c != 8'h11) $stop;
    @(negedge clk);
    if (c != 8'h24 || last != 8'h11) $stop;
    $display("OUTLINED_REGS_OK");
    $finish;
  end
endmodule
