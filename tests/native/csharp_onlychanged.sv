// Logic runs only when a value it reads has changed, and a register that no other
// process reads is stored at once. The checksum is what every simulator must get.
module stage #(parameter W = 8) (input logic clk, rst_n, en, input logic [W-1:0] d, output logic [W-1:0] q);
  always_ff @(posedge clk or negedge rst_n)
    if (!rst_n) q[W-1:0] <= '0;
    else q[W-1:0] <= en ? d[W-1:0] : q[W-1:0];
endmodule
module dut(input logic clk, input logic rst_n, input logic randclk, rand_vld, input logic [31:0] operand, output logic [31:0] out);
  logic [31:0] q1, q2, q3, mix, held, both, swapped;
  logic [129:0] wide, wider;
  logic [15:0] mem [0:7];
  logic [2:0] at;
  logic [7:0] parts, count, seen, late;
  logic half;
  // Chained registers: each reads the old value of the one before.
  stage #(32) s1(.clk, .rst_n, .en(rand_vld), .d(operand), .q(q1));
  stage #(32) s2(.clk, .rst_n, .en(1'b1), .d(q1), .q(q2));
  stage #(32) s3(.clk, .rst_n, .en(q1[0]), .d(mix), .q(q3));
  // Rarely changes, so its readers rarely run.
  assign held = {31'b0, &operand[5:0]};
  assign mix = (q1 ^ {q2[7:0], q2[31:8]}) + held;
  assign both = held[0] ? q3 + 1 : q3;
  // Reads its own register, and writes it in pieces.
  always_ff @(posedge clk) begin
    if (!rst_n) parts <= 0;
    else begin
      parts[3:0] <= parts[7:4] + mix[3:0];
      parts[7:4] <= parts[3:0];
      if (operand[1]) parts[2] <= ~parts[2];
    end
  end
  // Two registers that trade values.
  logic [31:0] x, y;
  always_ff @(posedge clk) if (!rst_n) x <= 1; else x <= y;
  always_ff @(posedge clk) if (!rst_n) y <= 2; else y <= x + {31'b0, operand[2]};
  assign swapped = x - y;
  always_ff @(posedge clk) if (!rst_n) wide <= '0; else wide <= {wide[97:0], both ^ swapped};
  assign wider = wide ^ (wide << 7);
  always_ff @(posedge clk) begin
    if (!rst_n) at <= 0;
    else if (operand[3]) at <= at + 1;
    if (rst_n && operand[4]) mem[at] <= mix[15:0];
  end
  // A clock made from a register, and a second one from outside.
  always_ff @(posedge clk) if (!rst_n) half <= 0; else half <= ~half;
  always_ff @(posedge half or negedge rst_n) if (!rst_n) count <= 0; else count <= count + mix[7:0];
  always_ff @(posedge randclk) seen <= rst_n ? seen + count : 8'd0;
  always_ff @(negedge clk) late <= parts;
  assign out = both ^ wider[129:98] ^ wider[31:0] ^ {mem[at], count, seen} ^ {24'b0, late};
endmodule
module t;
  logic clk = 0, rst_n = 0, randclk = 0;
  logic [31:0] operand = 32'h1234567, out, sum = 0;
  int cycle = 0;
  always #5 clk = ~clk;
  // Never at the same time as the other clock.
  initial begin #2; forever #15 randclk = ~randclk; end
  dut d(.clk, .rst_n, .randclk, .rand_vld(operand[7]), .operand, .out);
  initial for (int i = 0; i < 8; i++) d.mem[i] = 16'(i);
  always @(negedge clk) begin
    cycle = cycle + 1;
    rst_n = cycle > 3 && cycle != 40;
    // Often keeps the input, so that much stays as it is.
    if (cycle % 3 != 0) operand = {operand[30:0], operand[31] ^ operand[21] ^ operand[1] ^ operand[0]};
    if (cycle > 8) sum = {sum[30:0], sum[31]} ^ out;
    if (cycle == 500) begin
      $display("CHANGED %h", sum);
      $finish;
    end
  end
endmodule
