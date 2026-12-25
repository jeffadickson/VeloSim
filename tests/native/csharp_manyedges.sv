// More clocks than fit in one word, most of them quiet: both edges, a shared reset and an edge that starts another one.
module t;
  logic [149:0] c = 0; logic rst_n = 1; logic [31:0] r = 32'h1234567, sum = 0;
  logic [15:0] up [0:149], down [0:149]; logic late = 0; int chained = 0;
  for (genvar i = 0; i < 150; i++) begin : g
    always_ff @(posedge c[i] or negedge rst_n) if (!rst_n) up[i] <= 16'(i); else up[i] <= up[i] + r[15:0];
    always_ff @(negedge c[i]) down[i] <= up[i] ^ r[31:16];
  end
  always @(posedge c[149] or posedge c[3]) late <= ~late;
  always @(posedge late) chained <= chained + 1;
  initial begin
    foreach (up[i]) begin up[i] = 0; down[i] = 16'(i * 3); end
    #1 rst_n = 0; #1 rst_n = 1;
    repeat (3000) begin
      #1 c[r[7:0] % 150] = ~c[r[7:0] % 150];
      if (r[12:8] == 0) c[r[20:13] % 150] = 1;
      if (r[30:22] == 5) rst_n = ~rst_n;
      #1 sum = {sum[30:0], sum[31]} ^ {up[r[15:8] % 150], down[r[23:16] % 150]};
      r = {r[30:0], r[31] ^ r[21] ^ r[1] ^ r[0]};
    end
    $display("MANY_EDGES %h %0d %h", sum, chained, up[149]);
    $finish;
  end
endmodule
