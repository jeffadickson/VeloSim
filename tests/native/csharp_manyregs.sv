// Enough registers that a commit compares them in blocks. They have many widths, some change often and some hardly
// ever, and their readers are shared by neighbors, by registers far apart, or by nothing else.
module cell_ #(parameter int N = 0, W = 1) (input logic clk, en, input logic [63:0] d, output logic [63:0] near, far);
  logic [W-1:0] often = 0, rarely = 0, together = 0;
  logic [7:0] narrow = 0;
  always_ff @(posedge clk) begin
    if (en) often <= W'(d >> (N % 23));
    if (d[9:0] == 10'(N * 3)) rarely <= rarely + W'(N | 1);
    if (d[4:0] == 5'(N)) begin
      together <= together ^ W'({d, d});
      narrow <= narrow + 8'(N);
    end
  end
  assign near = 64'(often) ^ {56'b0, narrow} ^ 64'(together);
  assign far = 64'(rarely) + 64'(together >> (W / 2));
endmodule

module t;
  localparam int N = 160;
  logic clk = 0;
  always #5 clk = ~clk;
  logic [63:0] rnd = 64'h9e3779b97f4a7c15, near [N], far [N], sum = 0;
  for (genvar i = 0; i < N; i++) begin : g
    cell_ #(.N(i), .W(1 + (i * 37) % 130)) c(.clk, .en(rnd[i % 61] & rnd[(i * 7) % 59]), .d(rnd), .near(near[i]), .far(far[i]));
  end
  // Each group reads neighbors, and registers far apart.
  logic [63:0] mixed [16];
  for (genvar k = 0; k < 16; k++) begin : m
    always_comb begin
      mixed[k] = 64'(k);
      for (int i = 0; i < 10; i++) mixed[k] = {mixed[k][62:0], mixed[k][63]} ^ near[k * 10 + i] ^ (far[(k + i * 16) % N] << i);
    end
  end
  int cycle = 0;
  always @(negedge clk) begin
    cycle <= cycle + 1;
    rnd <= {rnd[62:0], rnd[63] ^ rnd[62] ^ rnd[60] ^ rnd[59]};
    for (int k = 0; k < 16; k++) sum = {sum[60:0], sum[63:61]} ^ mixed[k];
    if (cycle == 2000) begin
      $display("MANY_REGS %h", sum);
      $finish;
    end
  end
endmodule
