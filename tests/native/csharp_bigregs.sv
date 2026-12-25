// More than 32 KB of registers: a commit copies only the blocks that changed.
module lane #(parameter int N = 0) (input logic clk, input logic en, input logic [7:0] d, output logic [7:0] q, output logic [31:0] x);
  logic [1023:0] wide = 0; logic [31:0] n = N; logic [7:0] quiet = 0; logic both = 0; logic [2:0] s = 0;
  wire gated = clk & en;
  always_ff @(posedge gated) begin wide <= {wide[1015:0], d ^ 8'(N)}; n <= n * 5 + 32'(d); end
  always_ff @(posedge clk) begin quiet <= quiet + d; s <= s + 3'd1; if (s == 3) quiet <= 8'(N); end // Only processes read these
  always_ff @(posedge clk) q <= quiet;
  always @(posedge clk) if (d[0]) both <= ~both;
  always @(negedge clk) if (d[2:1] == 2) both = d[3];
  assign x = wide[31:0] ^ wide[1023:992] ^ n ^ {31'd0, both};
endmodule
module t;
  logic clk = 0; logic [7:0] d = 1; logic [7:0] q[400]; logic [31:0] x[400]; logic [31:0] sum, sumq; int cyc = 0; logic [15:0] late = 0;
  for (genvar i = 0; i < 400; i++) begin : g lane #(i) u(.clk, .en(cyc[2:0] != 3'(i)), .d(d + 8'(i)), .q(q[i]), .x(x[i])); end
  always_comb begin sum = 0; sumq = 0; for (int i = 0; i < 400; i++) begin sum = sum * 3 + x[i]; sumq = sumq * 7 + 32'(q[i]); end end
  initial begin
    for (int k = 0; k < 60; k++) begin
      #5 clk = 1; #1 late <= late + 16'(k); #4 clk = 0; #1;
      cyc = cyc + 1; d = d * 8'd13 + 8'd7;
      if (k == 10) force g[7].u.n = 32'h1234;
      if (k == 14) release g[7].u.n;
      if (k == 20) force g[9].u.quiet = 8'h55;
      if (k == 23) release g[9].u.quiet;
      if (k == 30) force g[11].u.wide[40:8] = 33'h1_2345_6789;
      if (k == 33) release g[11].u.wide[20:8];
      if (k == 40) release g[11].u.wide;
      #1 $display("%0d %h %h %h %h %h %b %h", k, sum, sumq, late, g[7].u.n, g[9].u.quiet, g[11].u.both, g[11].u.wide[63:0]);
    end
    $finish;
  end
endmodule
