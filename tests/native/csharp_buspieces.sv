// Logic that writes one piece of a bus doesn't feed logic that reads another piece,
// so none of these chains is a loop. The checksum is what every simulator must get.
typedef struct packed { logic [3:0] hi; logic [2:0] mid; logic lo; } fields_t;
module full_adder(input logic a, b, ci, output logic s, co);
  assign s = a ^ b ^ ci;
  assign co = (a & b) | (ci & (a ^ b));
endmodule
// Each stage reads the element before it.
module stage(input logic [15:0] in, output logic [15:0] out);
  assign out = {in[14:0], in[15]} + 16'd3;
endmodule
module dut(input logic clk, input logic [31:0] v, output logic [31:0] out);
  // A carry chain, written from the top bit down so that source order is wrong.
  logic [8:0] c;
  logic [7:0] s;
  for (genvar i = 7; i >= 0; i--) begin : add
    full_adder fa(.a(v[i]), .b(v[i+8]), .ci(c[i]), .s(s[i]), .co(c[i+1]));
  end
  assign c[0] = v[16];
  // An array chain.
  wire [15:0] link [0:4];
  for (genvar i = 3; i >= 0; i--) begin : chain
    stage st(.in(link[i]), .out(link[i+1]));
  end
  assign link[0] = v[15:0];
  // Elements numbered from the top, and from a negative bound.
  logic [7:0] down [3:0];
  logic [7:0] below [-2:1];
  assign down[0] = down[1] ^ 8'h11;
  assign down[1] = down[2] + 8'd1;
  assign down[2] = down[3] ^ v[7:0];
  assign down[3] = v[23:16];
  assign below[1] = below[0] + 8'd5;
  assign below[0] = below[-1] ^ v[31:24];
  assign below[-1] = ~below[-2];
  assign below[-2] = v[15:8];
  // Ascending and negative bit numbers.
  logic [0:7] up;
  logic [3:-4] low;
  assign up[4:7] = up[0:3] ^ v[3:0];
  assign up[0:3] = v[7:4];
  assign low[3:0] = low[-1:-4] + v[19:16];
  assign low[-4 +: 4] = v[23:20];
  // Fields of a record, and a select of a select.
  fields_t f;
  logic [1:0][15:0] rows;
  assign f.hi = {f.mid, f.lo} + 4'd1;
  assign f.mid = {f.lo, v[1:0]};
  assign f.lo = v[5];
  assign rows[1][7:0] = rows[1][15:8] ^ rows[0][7:0];
  assign rows[1][15:8] = rows[0][15:8] + 8'd1;
  assign rows[0] = v[15:0] ^ v[31:16];
  // Wider than a word.
  logic [159:0] wide;
  assign wide[159:96] = wide[95:32] + 64'd7;
  assign wide[95:64] = wide[31:0] ^ v;
  assign wide[63:32] = {wide[15:0], wide[31:16]};
  assign wide[31:0] = v * 32'd3;
  // Three pieces, one after the other.
  logic [11:0] near;
  assign near[11:8] = v[0] ? 4'd0 : near[7:4];
  assign near[7:4] = near[4 - 1 -: 4] ^ 4'h9;
  assign near[3:0] = v[11:8];
  // One block: a default, then pieces, with reads between them.
  logic [7:0] mix, seen;
  always_comb begin
    mix = v[7:0];
    if (v[8]) mix[3:0] = v[15:12];
    seen = {mix[3:0], mix[7:4]};
    mix[7:4] = mix[3:0] ^ seen[7:4];
    if (v[9]) mix[v[2:0]] = 1'b1;
  end
  // A position known only while running still reaches every reader.
  logic [7:0] spot;
  logic [3:0] taken;
  always_comb begin
    spot = '0;
    spot[v[12:10]] = 1'b1;
  end
  assign taken = {spot[7], spot[4], spot[1], spot[v[15:13]]};
  assign out = {s, c[8:1], mix, seen} ^ {link[4], link[2]} ^ {down[0], below[1], up, low} ^
               {f, rows[1][15:0], f} ^ wide[159:128] ^ wide[127:96] ^ {near, near, 4'd0, taken};
endmodule
module t;
  logic clk = 0;
  logic [31:0] v = 32'h1234567, out, sum = 0;
  int cycle = 0;
  dut d(.clk, .v, .out);
  always #5 clk = ~clk;
  always @(negedge clk) begin
    cycle = cycle + 1;
    sum = {sum[30:0], sum[31]} ^ out;
    v <= {v[30:0], v[31] ^ v[21] ^ v[1] ^ v[0]};
    if (cycle == 1000) begin
      $display("PIECES %h", sum);
      $finish;
    end
  end
endmodule
