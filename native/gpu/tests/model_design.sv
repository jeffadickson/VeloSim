// A design that checks itself: a queue beside a simple model of it, with ports of all kinds. With BROKEN it forgets one write in
// a rare case, and random inputs have to find that.
module checked #(parameter int BROKEN = 0) (
  input logic clk, input logic clk2, input logic rst_n, input logic [31:0] seed,
  input logic put, input logic get, input logic [99:0] word, input logic [4:0] list [0:2], input logic signed [15:0] a, input logic signed [15:0] b,
  output logic [99:0] head, output logic [3:0] count, output logic signed [31:0] product, output logic [4:0] sums [0:1], output logic [7:0] slow, output logic fail);
  logic [99:0] queue [0:7];
  logic [99:0] model [0:7];
  logic [3:0] rd, wr, held;
  wire full = count == 4'd8, empty = count == 4'd0;
  assign count = wr - rd;
  assign head = queue[rd[2:0]];
  assign product = a * b;
  always_comb begin
    sums[0] = list[0] + list[1];
    sums[1] = list[1] ^ list[2];
  end
  wire lost = BROKEN != 0 && count == 4'd6 && word[4:0] == 5'h1b && seed[1:0] != 2'd0;
  always_ff @(posedge clk or negedge rst_n)
    if (!rst_n) begin rd <= '0; wr <= '0; end
    else begin
      if (put && !full) begin wr <= wr + 1'b1; if (!lost) queue[wr[2:0]] <= word; end
      if (get && !empty) rd <= rd + 1'b1;
    end
  // The model moves everything on instead.
  always_ff @(posedge clk or negedge rst_n)
    if (!rst_n) held <= '0;
    else begin
      automatic logic [3:0] n = held;
      if (get && n != 0) begin
        for (int i = 0; i < 7; i++) model[i] <= model[i + 1];
        n = n - 1'b1;
      end
      if (put && held != 4'd8) begin model[n[2:0]] <= word; n = n + 1'b1; end
      held <= n;
    end
  assign fail = held != count || (!empty && head != model[0]);
  always_ff @(posedge clk2) slow <= slow * 8'd5 + 8'(word % 100'd77) + 8'(seed / 32'd3);
endmodule
