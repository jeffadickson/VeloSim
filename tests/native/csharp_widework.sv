// Vectors wider than 64 bits in the operations that have code of their own for each length: logic, add, subtract,
// compare, and shifts by amounts that only the simulation knows, from 0 to beyond the width. Then loops over the
// fields of structures, with a case in them. The checksum is what every simulator must get.
module wide #(parameter int W = 128) (input logic clk, rst, input logic [31:0] x, output logic [31:0] out);
  logic [W-1:0] a, b, q;
  logic signed [W-1:0] s;
  logic [11:0] by;
  logic [W-1:0] sum, difference, left, right, both, either, one, halves;
  logic signed [W-1:0] arithmetic;
  logic same, below, any;
  assign sum = a + b;
  assign difference = a - b;
  assign left = a << by;
  assign right = a >> by;
  assign arithmetic = s >>> by;
  assign both = a & ~b;
  assign either = (a | q) ^ b;
  assign one = (x[3] ? a : b) >> 37;               // A constant amount
  assign halves = {a[W/2-1:0], b[W-1:W/2]} ^ q;    // Put together and used at once
  assign same = a == q;
  assign below = a < b;
  assign any = |(a ^ q);
  function automatic logic [31:0] fold(input logic [W-1:0] v);
    fold = '0;
    for (int i = 0; i < W; i += 32) fold = {fold[30:0], fold[31]} ^ 32'(v >> i);
  endfunction
  always_ff @(posedge clk) if (rst) begin
    a <= W'(1); b <= '1; q <= W'(1); s <= '0; by <= '0; out <= '0;
  end else begin
    case (x[2:0])
      3'd0: a <= sum;
      3'd1: a <= {a[W-33:0], x};
      3'd2: a <= halves;
      3'd3: a <= either;
      3'd4: a <= '1;
      default: a <= q;
    endcase
    q <= x[4] ? a : difference;
    b <= x[5] ? {x, b[W-1:32]} : ~a;
    s <= {x, a[W-33:0]};
    by <= x[6] ? 12'(x[31:20] % (W + 3)) : x[7] ? {6'd0, x[13:8]} : x[8] ? 12'(W - 1) : 12'd64;
    out <= {out[28:0], out[31:29]} ^ fold(sum) ^ fold(difference) ^ {16'(fold(left)), 16'(fold(right))}
           ^ fold(arithmetic) ^ fold(both) ^ fold(one) ^ fold(halves) ^ {29'd0, same, below, any};
  end
endmodule

module fields(input logic clk, rst, input logic [31:0] x, output logic [31:0] out);
  typedef struct packed {logic valid; logic [2:0] kind; logic [39:0] data; logic [30:0] more;} item_t; // 75 bits
  typedef struct packed {item_t [3:0] items; logic [3:0] ready;} bundle_t;
  bundle_t in, result;
  bundle_t [2:0] grid;
  logic [7:0] total;
  always_comb begin
    result = in;
    total = '0;
    for (int i = 0; i < 4; i++) begin
      automatic logic [2:0] kind = in.items[i].kind;
      result.items[i].valid = in.items[3 - i].valid & in.ready[i];
      case (kind)
        3'd0, 3'd1: result.items[i].data = in.items[i].data + 40'(i);
        3'd2: begin
          result.items[i].more = ~in.items[i].more;
          total = total + 8'd1;
        end
        default: result.ready[i] = !in.ready[i];
      endcase
      for (int j = 0; j < 3; j++)
        if (grid[j].items[i].valid) total += 8'(grid[j].items[i].kind);
    end
  end
  always_ff @(posedge clk) if (rst) begin
    in <= '0; grid <= '0; out <= '0;
  end else begin
    for (int i = 0; i < 4; i++) begin
      in.items[i].data <= {result.items[i].data[7:0], x};
      in.items[i].kind <= x[i*3 +: 3];
      in.items[i].valid <= x[20 + i];
      in.ready[i] <= x[24 + i] ^ result.ready[i];
      in.items[i].more <= result.items[3 - i].more ^ 31'(x);
    end
    grid <= {grid[1:0], result};
    out <= {out[30:0], out[31]} ^ 32'(total) ^ result.items[1].data[35:4] ^ 32'(result.items[2].more) ^ {24'd0, result.items[3].kind, result.items[0].valid, result.ready};
  end
endmodule

module tb;
  logic clk = 0, rst = 1;
  logic [31:0] x = 32'h1357_9bdf, sum = '0;
  logic [31:0] out [0:13];
  wide #(65) w65(.clk, .rst, .x, .out(out[0]));
  wide #(100) w100(.clk, .rst, .x, .out(out[1]));
  wide #(128) w128(.clk, .rst, .x, .out(out[2]));
  wide #(129) w129(.clk, .rst, .x, .out(out[3]));
  wide #(164) w164(.clk, .rst, .x, .out(out[4]));
  wide #(192) w192(.clk, .rst, .x, .out(out[5]));
  wide #(200) w200(.clk, .rst, .x, .out(out[6]));
  wide #(256) w256(.clk, .rst, .x, .out(out[7]));
  wide #(300) w300(.clk, .rst, .x, .out(out[8]));
  wide #(511) w511(.clk, .rst, .x, .out(out[9]));
  wide #(1024) w1024(.clk, .rst, .x, .out(out[10]));
  wide #(1089) w1089(.clk, .rst, .x, .out(out[11]));
  wide #(1736) w1736(.clk, .rst, .x, .out(out[12]));
  fields f(.clk, .rst, .x, .out(out[13]));
  initial begin
    for (int n = 0; n < 3000; n++) begin
      #5 clk = 1;
      #5 clk = 0;
      rst = n < 2;
      x = {x[30:0], x[31] ^ x[21] ^ x[1] ^ x[0]} + 32'(n);
      for (int i = 0; i <= 13; i++) sum = {sum[30:0], sum[31]} ^ out[i];
    end
    if ($test$plusargs("show")) for (int i = 0; i <= 13; i++) $display("%0d %h", i, out[i]);
    $display("WIDE %h", sum);
    $finish;
  end
endmodule
