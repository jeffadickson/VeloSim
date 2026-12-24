// Registers that no other process reads are stored without a copy. Processes on the clock
// also move clocks and resets, and what those start must still see the old values.
module flop #(parameter W = 8) (input logic clk, rst_n, en, input logic [W-1:0] d, output logic [W-1:0] q);
  always_ff @(posedge clk or negedge rst_n)
    if (!rst_n) q[W-1:0] <= '0;
    else q[W-1:0] <= en ? d[W-1:0] : q[W-1:0];
endmodule
module circuit(input logic clk, input logic rst_n, input logic randclk, rand_vld, input logic [31:0] operand, output logic [31:0] out);
  logic [31:0] q1, q2, q3, mix, held, both, swapped;
  logic [129:0] wide, wider;
  logic [15:0] mem [0:7];
  logic [2:0] at;
  logic [7:0] parts, count, seen, late;
  logic half;
  // Chained registers: each reads the old value of the one before.
  flop #(32) s1(.clk, .rst_n, .en(rand_vld), .d(operand), .q(q1));
  flop #(32) s2(.clk, .rst_n, .en(1'b1), .d(q1), .q(q2));
  flop #(32) s3(.clk, .rst_n, .en(q1[0]), .d(mix), .q(q3));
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
  logic [15:0] mixed, after, own, twice, chain, pick;
  int cycle = 0;
  always #5 clk = ~clk;
  circuit d(.clk, .rst_n, .randclk, .rand_vld(operand[7]), .operand, .out);
  // Moved by processes on the clock, in the same step.
  logic divided = 0, gate = 0, derived;
  always @(posedge clk) divided = ~divided;
  always @(posedge clk) randclk = (cycle % 5) == 2;
  always @(negedge clk) gate = mixed[5];
  assign derived = gate & divided;
  // Runs in the same step as the process that moves its clock, and sees the registers before the edge.
  always_ff @(posedge divided) after <= mixed + 16'd3;
  always_ff @(posedge derived) chain <= {chain[14:0], mixed[3] ^ own[2]};
  always_ff @(posedge clk) mixed <= mixed + operand[15:0];
  // Its own register, on two clocks that rise together every second time.
  always_ff @(posedge clk or posedge divided) if (operand[9]) own <= own + 16'd1;
  always_ff @(posedge clk or posedge divided) begin
    twice <= twice + 16'd1;
    if (twice[0]) twice[15:8] <= operand[7:0];
  end
  assign pick = after ^ chain ^ own ^ twice;
  always @(negedge clk) begin
    cycle = cycle + 1;
    rst_n = cycle > 3 && cycle != 40;
    if (cycle % 3 != 0) operand = {operand[30:0], operand[31] ^ operand[21] ^ operand[1] ^ operand[0]};
    if (cycle > 8) sum = {sum[30:0], sum[31]} ^ out ^ {pick, mixed};
    if (cycle == 500) begin
      $display("DIRECT %h", sum);
      $finish;
    end
  end
endmodule
