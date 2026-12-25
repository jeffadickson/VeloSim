// Buses that are only used in fixed pieces become one variable per piece. These also reach
// the cases around it: rows of rows, pieces that overlap, and buses that must stay whole.
// The checksum is what every simulator must get.
typedef struct packed { logic [70:0] tag; logic valid; logic [4:0] way; } entry_t;
module flop #(parameter W = 1) (input logic clk, input logic [W-1:0] d, output logic [W-1:0] q);
  initial q = '0;
  always_ff @(posedge clk) q <= d;
endmodule
module dut(input logic clk, input logic [31:0] v, output logic [31:0] out);
  // One bit per bank and row, each set by its own assignment and used by its own register.
  logic [3:0][7:0] bank_sel, bank_sel_q;
  logic [3:0][7:0][8:0] bank_data, bank_q;
  for (genvar i = 0; i < 4; i++) begin : bank
    for (genvar j = 0; j < 8; j++) begin : row
      assign bank_sel[i][j] = v[j] & (v[9:8] == 2'(i)) | v[10 + j];
      assign bank_data[i][j] = {v[i], v[j +: 8]};
      flop #(1) sel(.clk, .d(bank_sel[i][j]), .q(bank_sel_q[i][j]));
      flop #(9) data(.clk, .d(bank_sel[i][j] ? bank_data[i][j] : bank_q[i][j]), .q(bank_q[i][j]));
    end
  end
  // The registers' own buses are also read whole or at a variable position.
  logic [35:0] picked;
  assign picked = {bank_q[0][v[2:0]], bank_q[1][v[5:3]], bank_q[2][v[8:6]], bank_q[3][v[11:9]]};
  // Records wider than a word, of which single fields and bits are used.
  entry_t [2:0] entry_in, entry;
  for (genvar i = 0; i < 3; i++) begin : cam
    assign entry_in[i].tag = {v[6:0], v ^ 32'(i), ~v};
    assign entry_in[i].valid = v[i] | entry[i].valid & ~v[31];
    assign entry_in[i].way = v[7 + i +: 5];
    flop #(71) tag(.clk, .d(entry_in[i].tag), .q(entry[i].tag));
    flop #(6) rest(.clk, .d({entry_in[i].valid, entry_in[i].way}), .q({entry[i].valid, entry[i].way}));
  end
  logic [2:0] hit;
  for (genvar i = 0; i < 3; i++) assign hit[i] = entry[i].valid & entry[i].tag[33] ^ (entry[i].tag[70:66] == entry[i].way);
  // Writes that overlap belong together, from two blocks and from one.
  logic [23:0] lapped;
  always_comb begin
    lapped[11:0] = v[11:0];
    if (v[12]) lapped[7:4] = v[19:16];
    lapped[23:12] = lapped[11:0] + 12'd5;
  end
  // Nothing uses the top half.
  logic [1:0][7:0] half;
  assign half[0] = v[7:0] + 8'd1;
  // A piece that only passes on another one, into a port and out again.
  logic [2:0][15:0] pass, passed;
  assign pass[0] = v[15:0] + 16'd9;
  assign pass[1] = pass[0];
  assign pass[2] = passed[1];
  for (genvar i = 0; i < 3; i++) begin : through
    wire [15:0] same = pass[i];
    assign passed[i] = same;
  end
  // Numbered upward, and from a negative bound.
  logic [0:2][0:4] up;
  logic [3:-4] low;
  assign up[0] = v[4:0];
  assign up[1] = up[0] + 5'd3;
  assign up[2][0:1] = up[1][3:4];
  assign up[2][2:4] = v[30:28];
  assign low[3:0] = low[-1:-4] ^ v[27:24];
  assign low[-1:-4] = v[23:20];
  // The clocked block reads pieces, and one of them is used by a function too.
  logic [1:0][31:0] sum;
  function automatic logic [31:0] turn(input logic [31:0] x);
    return {x[0], x[31:1]};
  endfunction
  assign sum[0] = v + 32'd77;
  assign sum[1] = turn(sum[0]);
  logic [31:0] held;
  initial held = '0;
  always_ff @(posedge clk) begin
    if (sum[1][3]) held <= held ^ sum[0];
    else held[15:0] <= sum[1][20:5];
  end
  assign out = held ^ picked[35:4] ^ {28'b0, picked[3:0]} ^ {29'b0, hit} ^ {8'b0, lapped[23:12], lapped[11:0]} ^
               {16'b0, 8'b0, half[0]} ^ {pass[2], passed[2]} ^ {17'b0, up[0], up[1], up[2]} ^ {24'b0, low[3:0], low[-1:-4]} ^
               {bank_sel_q[3], bank_sel_q[2], bank_sel_q[1], bank_sel_q[0]};
endmodule
module t;
  logic clk = 0;
  logic [31:0] v = 32'h1234_5678, out, sum = 32'h811c_9dc5;
  dut dut(.*);
  initial begin
    for (int n = 0; n < 2000; n++) begin
      #5 clk = 1;
      #5 clk = 0;
      sum = (sum ^ out) * 32'h0100_0193;
      v <= {v[30:0], v[31] ^ v[21] ^ v[1] ^ v[0]} + 32'(n);
    end
    $display("SPLITBUS %h", sum);
    $finish;
  end
endmodule
