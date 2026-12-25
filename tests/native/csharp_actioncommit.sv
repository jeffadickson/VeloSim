// So many registers that a commit copies only the blocks that differ. A clocked process and the action of an assertion write one of them.
module bank #(parameter int N = 0) (input logic clk, input logic [63:0] d, output logic [63:0] q);
  logic [4095:0] wide = 0; logic [63:0] c = 0, e = 0, f = 0, g = 0, h = 0;
  always_ff @(posedge clk) begin c <= c ^ d; if (d[6:0] == 7'(N)) wide <= {wide[4031:0], d}; e <= c; f <= e ^ d; g <= f + e; h <= g; end
  assign q = c ^ e ^ f ^ g ^ h ^ wide[4095:4032];
endmodule
module t;
  localparam int N = 100;
  logic clk = 0; always #5 clk = ~clk;
  logic slow = 0; always #35 slow = ~slow;
  logic [63:0] x = 0, sum = 0;
  logic [63:0] rnd = 64'h9e3779b97f4a7c15, q [N], all; int cycle = 0;
  for (genvar i = 0; i < N; i++) begin : u bank #(.N(i)) x(.clk, .d(rnd), .q(q[i])); end
  always_comb begin all = 64'(cycle) ^ rnd; foreach (q[i]) all = {all[62:0], all[63]} ^ q[i]; end
  always @(posedge clk) if (cycle % 5 == 0) begin x <= x ^ 64'h100; rnd <= {rnd[62:0], rnd[63] ^ rnd[62] ^ rnd[60] ^ rnd[59]}; end
  a: assert property (@(negedge slow) cycle % 3 != 1) x <= x + 1; else ;
  always @(posedge clk) begin
    cycle <= cycle + 1; sum = {sum[62:0], sum[63]} ^ x ^ all;
    if (cycle % 50 == 7) $display("%0d %0d %h", cycle, x, sum);
    if (cycle == 400) $finish;
  end
  always @(negedge clk) if (cycle % 90 == 3) $display("neg %0d", x);
endmodule
