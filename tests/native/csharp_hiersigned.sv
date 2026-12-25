// Signed variables read through a hierarchical name keep their sign when they are shifted, compared, divided,
// widened and printed.
module leaf(input logic signed [15:0] from);
  logic signed [15:0] v;
  wire signed [7:0] net = from[7:0];
  logic [15:0] plain;
  int whole;
  typedef struct packed { logic signed [7:0] low; logic [7:0] bits; } pair;
  pair p;
  assign v = from;
  assign plain = from;
  always_comb whole = from * 3;
  always_comb p = {from[7:0], from[7:0]};
endmodule

module tb;
  logic signed [15:0] a = -100;
  logic clk = 0;
  localparam int N = 2;
  leaf u(a);
  if (1) begin : g
    logic signed [15:0] v;
    assign v = a;
  end
  for (genvar i = 0; i < N; ++i) begin : s
    logic signed [15:0] v;
    assign v = a - 16'(i);
  end
  logic signed [15:0] shifted, divided, plain;
  logic signed [31:0] wide, net, member, bits;
  logic signed [31:0] stored;
  logic less, plain_less;
  assign shifted = s[N-1].v >>> 1;
  assign divided = g.v / 7;
  assign plain = u.plain >>> 1;
  assign wide = u.v;
  assign net = u.net;
  assign member = u.p.low;
  assign bits = u.p.bits;
  assign less = g.v < 3;
  assign plain_less = u.plain < 3;
  always_ff @(posedge clk) stored <= u.v + (tb.u.v >>> 2) + u.whole % 7;
  initial begin
    for (int i = 0; i < 2; ++i) begin
      #1 clk = 1;
      #1 clk = 0;
      $display("HIER_SIGNED %0d %0d %0d %0d %0d %0d %0d %b%b %0d", shifted, divided, plain, wide, net, member, bits, less, plain_less, stored);
      $display("HIER_SIGNED %0d %0d %0d %0d %0d", g.v, u.v, u.whole, u.net, u.p.low);
      a = 100;
    end
    $finish;
  end
endmodule
