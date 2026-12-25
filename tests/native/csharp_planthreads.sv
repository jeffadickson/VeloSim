// A design that three threads share: chains that cross each other, registers behind gated clocks, memories, and output in
// the middle. The result must be the same as on one thread.
module stage #(parameter int N = 0) (input logic clk, en, input logic [31:0] a, b, output logic [31:0] y, output logic odd);
  logic [31:0] r = 32'(N) * 32'h9e3779b9, s = 0, mem [16];
  logic [31:0] turned;
  initial for (int i = 0; i < 16; i++) mem[i] = 32'(i * N);
  always_ff @(posedge clk) begin
    if (en) r <= turned + 32'(N);
    mem[turned[3:0]] <= turned;
    if (odd) s <= s + mem[r[7:4]];
  end
  // Long enough that handing results to another thread can pay
  for (genvar k = 0; k < 40; k++) begin : m
    logic [31:0] v;
    if (k == 0) assign v = a ^ r;
    else if (k == 1) assign v = b + s;
    else assign v = ({m[k-1].v[26:0], m[k-1].v[31:27]} + m[k-2].v) ^ {r[7:0], s[31:8]} ^ (m[k-1].v >> (k % 13));
  end
  assign turned = {m[39].v[7:0], m[39].v[31:8]} ^ m[38].v;
  assign odd = ^turned;
  if (N % 5 == 0) assign y = r; // Chains of four, then a register
  else assign y = turned + s;
endmodule

module t;
  localparam int N = 30;
  logic clk = 0;
  always #5 clk = ~clk;
  logic gate = 0, gclk;
  int cycle = 0;
  always_latch if (!clk) gate = cycle[1];
  assign gclk = clk & gate;
  logic [31:0] sum [N];
  for (genvar i = 0; i < N; i++) begin : g
    logic [31:0] a, b, y;
    logic odd;
    if (i % 5 == 0) assign a = 32'(cycle);
    else assign a = g[i-1].y;
    if (i % 5 == 4 && i > 5) assign b = g[i-8].y; // Another chain, which may run elsewhere
    else assign b = g[(i / 5 * 5 + i % 5 * 15 + 10) % N].y;
    stage #(i) u (.clk(i % 3 == 0 ? gclk : clk), .en(cycle[0] ^ (i % 4 == 0)), .a, .b, .y, .odd);
    initial sum[i] = 0;
    always @(posedge clk) sum[i] <= {sum[i][30:0], sum[i][31]} ^ y ^ 32'(odd);
  end
  logic [31:0] all;
  always @(posedge clk) begin
    cycle <= cycle + 1;
    if (cycle % 100 == 0) begin
      all = 0;
      for (int i = 0; i < N; i++) all = {all[28:0], all[31:29]} ^ sum[i];
      $display("%0d %h", cycle, all);
    end
    if (cycle == 400) $finish;
  end
endmodule
