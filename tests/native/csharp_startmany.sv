// Initial blocks set registers in a design so large that a commit copies only the blocks that differ.
module gate (input logic i, ce, output logic o);
  logic latched, enable;
  always @(i or ce) if (!i) latched <= ce;
  always @(latched) enable <= latched;
  assign o = i && enable;
endmodule
module bank #(parameter int N = 0) (input logic clk, input logic [63:0] d, output logic [63:0] q);
  logic [4095:0] wide; initial wide = {64{64'(N)}};
  logic gated;
  logic [63:0] a, b, c, e, once, twice; logic [31:0] mem [4];
  initial a = 64'(N) * 64'h9e3779b97f4a7c15;
  initial begin b <= 64'(N); c = ~64'(N); end
  initial begin e = 64'(N) << 9; e[7:0] <= 8'h5a; once = 64'(N) ^ 64'h77; end
  initial begin twice <= 64'(N) * 3; for (int i = 0; i < 4; i++) mem[i] = 32'(i * N); end
  if (N < 3) gate g(.i(clk), .ce(d[N * 7] ^ d[N * 5 + 40]), .o(gated));
  else assign gated = clk;
  always_ff @(posedge gated) begin a <= a + d; b <= a ^ {b[62:0], b[63]}; end
  always_ff @(posedge clk) begin c <= c ^ d; if (d[6:0] == 7'(N)) begin e <= d; wide <= {wide[4031:0], d}; end
    if (d[9:0] == 10'(N)) once <= once + d; if (d[8:0] == 9'(N)) mem[d[10:9]] <= twice[31:0]; end
  always_ff @(negedge clk) if (d[8:0] == 9'(N * 3)) twice <= twice ^ {once[31:0], once[63:32]};
  logic [63:0] mix, spin; assign mix = a * 64'h2545f4914f6cdd1d ^ c; always_comb spin = {mix[40:0], mix[63:41]} + e;
  assign q = spin ^ a ^ {b[31:0], b[63:32]} ^ c ^ e ^ wide[4095:4032] ^ once ^ {twice[62:0], twice[63]} ^ {mem[0], mem[1]} ^ {mem[2], mem[3]};
endmodule
module csharp_startmany;
  localparam int N = 100;
  logic [63:0] seen; initial begin #1 seen = all; repeat (3) @(negedge clk) seen = {seen[62:0], seen[63]} ^ all; $display("%h", seen); end
  logic clk = 0; initial forever #5 clk = ~clk;
  logic [63:0] rnd = 64'h9e3779b97f4a7c15, q [N], all, sum = 0; int cycle = 0;
  for (genvar i = 0; i < N; i++) begin : u bank #(.N(i)) x(.clk, .d(rnd), .q(q[i])); end
  always_comb begin all = 0; foreach (q[i]) all = {all[62:0], all[63]} ^ q[i]; end
  always @(posedge clk) begin
    cycle <= cycle + 1; rnd <= {rnd[62:0], rnd[63] ^ rnd[62] ^ rnd[60] ^ rnd[59]}; sum <= {sum[62:0], sum[63]} ^ all;
    if (cycle == 1500) begin $display("START_VALUES %h", sum); $finish; end
  end
endmodule
