// Twenty small memories of wide elements that are stored in parts: bytes chosen by a mask, two parts of one element by
// separate statements, a whole element and then a part of it, and two elements in turn. Few are written in one step.
module bank #(parameter int W = 100, D = 8, K = 0) (input logic clk, rst, input logic [15:0] en, input logic [2:0] at, other,
                                                    input logic [W-1:0] d, output logic [W-1:0] q);
  logic [W-1:0] mem [0:D-1];
  assign q = mem[other];
  initial foreach (mem[i]) mem[i] = W'(i + K);
  always_ff @(posedge clk) if (en[15:11] == 5'(K)) begin
    for (int b = 0; b < W / 8; b++) if (en[b % 11]) mem[at][b * 8 +: 8] <= d[b * 8 +: 8];
    if (en[3:0] == 1) mem[at] <= ~d;
    if (en[4]) mem[at][W-1 -: 5] <= 5'(K);
    if (en[5]) begin mem[other][3:0] <= d[3:0]; mem[at][7:4] <= d[7:4]; mem[other][at] <= 1'b1; end
    if (en[6]) mem[d[2:0]][d[6:0] +: 9] <= d[20:12];
  end
endmodule
module t;
  logic clk = 0, rst = 0;
  logic [127:0] x = 128'h0123456789abcdeffedcba9876543211;
  logic [31:0] hash = 0;
  int n = 0;
  logic [139:0] q [0:19];
  always #5 clk = ~clk;
  for (genvar g = 0; g < 20; g++) begin : banks
    localparam int W = g % 3 == 0 ? 100 : g % 3 == 1 ? 72 : 140;
    logic [W-1:0] out;
    bank #(.W(W), .K(g)) b (.clk, .rst, .en(x[15:0]), .at(x[18:16]), .other(x[21:19]), .d(W'({x[60:0], x})), .q(out));
    assign q[g] = 140'(out);
  end
  always @(posedge clk) begin
    n <= n + 1;
    x <= {x[126:0], x[127] ^ x[125] ^ x[100] ^ x[98]} ^ (128'(n) << 40);
    hash <= {hash[26:0], hash[31:27]} ^ q[n % 20][31:0] ^ q[(n + 7) % 20][71:40] ^ 32'(q[(n + 3) % 20] >> 72);
  end
  initial begin
    repeat (20000) @(posedge clk);
    $display("MANY_PARTS %h %h", hash, q[19] ^ q[4] ^ q[8]);
    $finish;
  end
endmodule
