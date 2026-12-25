// The clock and the initial block below run on a schedule made at compile time, without coroutines. Logic must still
// settle after each step of the initial block, whatever that step writes, and stay untouched otherwise.
module pipe(input logic clk, rst_n, en, input logic [31:0] d, input logic [3:0] mode, output logic [31:0] q, input logic s1_sva_ok);
  logic [31:0] a, b, mixed, rotated;
  always_comb begin
    unique case (mode[1:0])
      2'd0: mixed = a + b;
      2'd1: mixed = a ^ {b[15:0], b[31:16]};
      2'd2: mixed = a - b;
      default: mixed = s1_sva_ok ? ~a : a;
    endcase
  end
  assign rotated = {mixed[30:0], mixed[31]} + {28'b0, mode};
  always_ff @(posedge clk or negedge rst_n)
    if (!rst_n) begin a <= 1; b <= 2; end
    else if (en) begin a <= d ^ rotated; b <= a; end
  assign q = rotated ^ b;
endmodule
module t;
  logic clk = 0, rst_n = 0, en = 0, ok = 1;
  logic [31:0] d = 32'h1234567, q, sum = 0;
  logic [3:0] mode = 0;
  wire [31:0] seen = q + {28'b0, mode};
  int cycle = 0;
  pipe p(.clk, .rst_n, .en, .d, .mode, .q, .s1_sva_ok(ok));
  always #5 clk = ~clk;
  initial begin
    repeat (4) @(negedge clk);
    rst_n = 1;
    @(negedge clk);
    en = 1;
    repeat (20) @(negedge clk);
    mode = 1;
    sum = sum ^ seen;             // Before logic has settled
    @(posedge clk);
    mode <= 2;
    repeat (30) @(negedge clk);
    mode = 3;
    ok = 0;
    repeat (7) @(posedge clk);
    en <= 0;
    @(negedge clk);
    rst_n = 0;
    @(negedge clk);
    rst_n = 1;
    en = 1;
    mode = 1;
    repeat (50) @(negedge clk);
    $display("WAIT_SKIP %h %0d", sum, cycle);
    $finish;
  end
  always @(posedge clk) begin
    cycle <= cycle + 1;
    d <= {d[30:0], d[31] ^ d[21] ^ d[1] ^ d[0]};
    sum <= {sum[30:0], sum[31]} ^ seen;
  end
endmodule
