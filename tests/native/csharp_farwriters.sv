// Parts of one large structure that many blocks set must not make all of them run together.
module slice #(parameter int K = 0) (input logic [31:0] a, input logic [15:0][31:0] all, output logic [31:0] y);
  always_comb begin
    y = a + K;
    for (int n = 0; n < 40; n++) for (int i = 0; i < K; i++) y = (y ^ all[i]) * 32'h01000193 + (y >> 3);
  end
endmodule
module t;
  logic clk = 0; logic [15:0][31:0] r, y; logic [7:0] n = 0; logic [31:0] fast = 0;
  initial for (int i = 0; i < 16; i++) r[i] = i * 77;
  assign y[0] = r[0];
  for (genvar k = 1; k < 16; k++) begin : g slice #(k) s(.a(k == 15 ? r[k] ^ fast : r[k]), .all(y), .y(y[k])); end
  always @(posedge clk) begin n <= n + 1; fast <= fast + 3; if (n % 8 == 3) r[n[6:3]] <= y[n[6:3]] ^ {24'd0, n}; end
  initial begin
    for (int i = 0; i < 200; i++) begin #5 clk = 1; #5 clk = 0; if (i % 9 == 0) $display("%0d %h", i, y); end
    $finish;
  end
endmodule
