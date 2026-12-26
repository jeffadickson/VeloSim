// So many registers that a commit copies only the blocks that differ. Two processes write one of them, and only the first
// also writes something that logic reads.
module gate (input logic i, ce, output logic o);
  logic latched, enable;
  always @(i or ce) if (!i) latched <= ce;
  always @(latched) enable <= latched;
  assign o = i && enable;
endmodule
module bank #(parameter int N = 0) (input logic clk, input logic [63:0] d, output logic [63:0] q);
  logic [4095:0] wide = 0; logic gated;
  logic [63:0] a = 0, b = 0, c = 0, e = 0;
  if (N < 3) gate g(.i(clk), .ce(d[N * 7] ^ d[N * 5 + 40]), .o(gated));
  else assign gated = clk;
  always_ff @(posedge gated) begin a <= a + d; b <= a ^ {b[62:0], b[63]}; end
  always_ff @(posedge clk) begin c <= c ^ d; if (d[6:0] == 7'(N)) begin e <= d; wide <= {wide[4031:0], d}; end end
  logic [63:0] two = 0, used = 0;
  always @(posedge clk) if (d[2:0] == 0) begin two <= d; used <= used + d; end
  always @(negedge clk) if (d[3:0] == 5) two <= ~d;
  logic [63:0] e2 = 0;
  always_ff @(posedge clk) e2 <= e2 ^ two;
  assign q = used ^ e2 ^ a ^ {b[31:0], b[63:32]} ^ c ^ e ^ wide[4095:4032];
endmodule
module t;
  localparam int N = 100;
  logic clk = 0; always #5 clk = ~clk;
  logic [63:0] rnd = 64'h9e3779b97f4a7c15, q [N], all, sum = 0; int cycle = 0;
  for (genvar i = 0; i < N; i++) begin : u bank #(.N(i)) x(.clk, .d(rnd), .q(q[i])); end
  always_comb begin all = 0; foreach (q[i]) all = {all[62:0], all[63]} ^ q[i]; end
  always @(posedge clk) begin
    cycle <= cycle + 1; rnd <= {rnd[62:0], rnd[63] ^ rnd[62] ^ rnd[60] ^ rnd[59]}; sum <= {sum[62:0], sum[63]} ^ all;
    if (cycle == 1500) begin $display("TWO_WRITERS %h", sum); $finish; end
  end
endmodule
