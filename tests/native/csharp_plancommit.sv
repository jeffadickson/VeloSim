// Registers and memories that three threads commit together: wide elements stored whole and in parts, a narrow memory stored
// by bytes, a small one that is copied, and registers of several widths. Each bank reads its neighbors' registers.
module bank #(parameter int W = 100, K = 0) (input logic clk, input logic [63:0] x, input logic [W-1:0] d, input logic [31:0] near,
                                             output logic [W-1:0] q, output logic [31:0] sum);
  logic [W-1:0] wide [0:63];
  logic [31:0] words [0:255];
  logic [7:0] few [0:3];
  logic [W-1:0] last;
  logic [6:0] count;
  initial begin
    foreach (wide[i]) wide[i] = W'(i + K);
    foreach (words[i]) words[i] = i * K;
    foreach (few[i]) few[i] = 8'(i);
    last = 0; count = 7'(K); sum = K;
  end
  assign q = wide[x[9:4]] ^ last;
  always_ff @(posedge clk) begin
    for (int b = 0; b < W / 8; b++) if (x[(b + K) % 64]) wide[x[5:0]][b * 8 +: 8] <= d[b * 8 +: 8];
    if (x[14:12] == 3'(K)) wide[x[5:0]] <= ~d;
    if (x[15]) begin wide[x[9:4]][3:0] <= near[3:0]; wide[x[5:0]][W-1 -: 5] <= 5'(K); end
    for (int b = 0; b < 4; b++) if (x[20 + b]) words[x[31:24] ^ 8'(K)][b * 8 +: 8] <= near[b * 8 +: 8];
    few[count[1:0]] <= few[count[1:0]] + near[7:0];
    count <= count + 7'(x[3:0]);
    if (x[16]) last <= {last[W-2:0], ^d};
  end
  always_ff @(posedge clk) sum <= {sum[30:0], sum[31]} ^ near ^ words[x[31:24]] ^ 32'(q >> 40) ^ 32'(few[x[1:0]]);
endmodule
module t;
  logic clk = 0;
  logic [127:0] x = 128'h0123456789abcdeffedcba9876543211;
  logic [31:0] sum [0:11];
  logic [139:0] q [0:11];
  logic [31:0] all;
  int n = 0;
  always #5 clk = ~clk;
  for (genvar g = 0; g < 12; g++) begin : banks
    localparam int W = g % 3 == 0 ? 100 : g % 3 == 1 ? 72 : 140;
    logic [W-1:0] out;
    bank #(.W(W), .K(g)) b (.clk, .x(64'(x >> g)), .d(W'({x[60:0], x})), .near(sum[(g + 5) % 12]), .q(out), .sum(sum[g]));
    assign q[g] = 140'(out);
  end
  always @(posedge clk) begin
    n <= n + 1;
    x <= {x[126:0], x[127] ^ x[125] ^ x[100] ^ x[98]} ^ (128'(n) << 40);
  end
  always_comb begin
    all = 0;
    foreach (sum[i]) all = {all[28:0], all[31:29]} ^ sum[i];
  end
  initial begin
    repeat (20000) @(posedge clk);
    $display("PLAN_COMMIT %h %h %h", all, q[2] ^ q[4], q[9]);
    $finish;
  end
endmodule
