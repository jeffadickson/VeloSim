// Many registers share a clock and a reset that reaches them through ports. The model tests the
// reset once, and compares the registers with their old values in blocks.
module flop(input logic clk, rst_n, input logic [7:0] d, output logic [7:0] q);
  always_ff @(posedge clk or negedge rst_n) if (!rst_n) q <= 8'd0; else q <= d;
endmodule
module lane(input logic clk, rst_n, input logic [7:0] in, output logic [7:0] out);
  logic [7:0] stage [0:16];
  assign stage[0] = in;
  for (genvar i = 0; i < 16; i++) begin : g
    logic [7:0] d;
    // Most of these change only now and then.
    assign d = (i % 3) ? stage[i] & 8'h11 : stage[i] + 8'(i);
    flop f(.clk, .rst_n, .d, .q(stage[i + 1]));
  end
  assign out = stage[16] ^ stage[5] ^ stage[9];
endmodule
module t;
  logic clk = 0, rst_n = 0;
  logic [31:0] v = 32'h1234567, sum = 0;
  logic [7:0] out [0:19];
  int cycle = 0;
  for (genvar i = 0; i < 20; i++) begin : l
    lane u(.clk, .rst_n, .in(v[7:0] ^ 8'(i * 11)), .out(out[i]));
  end
  always #5 clk = ~clk;
  always @(negedge clk) begin
    cycle = cycle + 1;
    // Also a reset between two clock edges, long after the start.
    rst_n = cycle > 3 && cycle != 60;
    for (int i = 0; i < 20; i++) sum = {sum[30:0], sum[31]} ^ {24'd0, out[i]};
    if (cycle % 4 != 0) v = {v[30:0], v[31] ^ v[21] ^ v[1] ^ v[0]};
    if (cycle == 200) begin
      $display("RESET %h", sum);
      $finish;
    end
  end
endmodule
