// Several clocks and resets, whose edges are found together, and small processes on each that run together. Resets also
// come without a clock edge, two clocks move in one step, and one clock is divided from another.
module part #(parameter int ID = 0) (input logic clk, rst_n, clear, input logic [15:0] d, output logic [15:0] q);
  logic [15:0] mem [0:7];
  logic [15:0] plain, low, high, read, both;
  logic [2:0] at;
  always_ff @(posedge clk) plain <= d + 16'(ID);
  always_ff @(posedge clk or negedge rst_n) if (!rst_n) low <= 16'(ID); else low <= low ^ plain;
  always_ff @(posedge clk or posedge clear) if (clear) high <= '1; else if (d[0]) high <= high + low;
  always_ff @(posedge clk or negedge rst_n or posedge clear)
    if (!rst_n) both <= 0; else if (clear) both <= 16'h5a5a; else both <= {both[14:0], both[15] ^ d[3]};
  always_ff @(posedge clk) if (d[1]) mem[at] <= high; else read <= mem[at];
  always_ff @(posedge clk) if (!rst_n) at <= 0; else at <= at + 3'd3;
  always_ff @(negedge clk) q <= read ^ both ^ high;
endmodule
module t;
  logic clk = 0, slow = 0, rst_n = 1, clear = 0;
  logic [15:0] lfsr = 16'hace1, qa, qb, qc, qd;
  logic div = 0;
  logic [31:0] sum = 0;
  int fell = 0;
  part #(1) a(.clk(clk), .rst_n, .clear, .d(lfsr), .q(qa));
  part #(2) b(.clk(slow), .rst_n, .clear, .d(lfsr ^ qa), .q(qb));
  part #(3) c(.clk(div), .rst_n, .clear(clear & qa[0]), .d(qb), .q(qc));
  part #(4) d(.clk(clk & ~div), .rst_n, .clear, .d(qc ^ lfsr), .q(qd));
  always #5 clk = ~clk;
  always #15 slow = ~slow;
  always @(posedge clk) div <= ~div;
  always @(posedge clk) lfsr <= {lfsr[14:0], lfsr[15] ^ lfsr[13] ^ lfsr[12] ^ lfsr[10]};
  always @(negedge clk) sum <= {sum[30:0], sum[31]} ^ {qa, qb} ^ {qc, qd};
  always @(negedge rst_n) fell <= fell + 1;
  initial begin
    #2 rst_n = 0; clear = 1;
    #20 clear = 0;
    #11 rst_n = 1;
    #400 rst_n = 0;       // Alone
    #1 rst_n = 1;
    #300 clear = 1;
    #3 clear = 0;
    #96 rst_n = 0;        // Shortly after an edge
    #40 rst_n = 1;
    #1000 $display("MANY_CLOCKS %h %h %h %h %h %0d", sum, qa, qb, qc, qd, fell);
    $finish;
  end
endmodule
