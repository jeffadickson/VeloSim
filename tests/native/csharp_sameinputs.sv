// Two inputs of an instance are the same signal outside, and the models watch the inputs of their processes.
module two(input logic [7:0] a, b, input logic c, output int n);
  initial n = 0;
  always @(a or b or c) n <= n + 1;
endmodule
module pair(input logic c, input int at, output int same, other);
  logic [7:0] x = 0, y = 0;
  two s(.a(x), .b(x), .c, .n(same));
  two o(.a(x), .b(y), .c, .n(other));
  always @(at) begin x = 8'(at); y = 8'(at >> 8); end
endmodule
module t;
  logic c = 0;
  int at [130], same [130], other [130];
  for (genvar i = 0; i < 130; i++) begin : g
    pair p(.c, .at(at[i]), .same(same[i]), .other(other[i]));
  end
  initial begin
    #1 at[3] = 1;
    #1 at[3] = 2;
    #1 at[3] = 258;
    #1 c = 1;
    #1 $display("%0d %0d %0d %0d", same[3], other[3], same[129], other[129]);
    $finish;
  end
endmodule
