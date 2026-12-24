// Combinational items that read and write parts of the same variables settle
// together. The rest of the design is evaluated once.
module cell_xor(input logic a, b, output logic y);
  // The default is not a change: the pass ends with the same value.
  always_comb begin
    y = 0;
    if (a != b) y = 1;
  end
endmodule
module chain #(parameter int N = 48)(input logic [N-1:0] d, output logic [N:0] carry);
  // Drivers appear from the last link to the first.
  for (genvar i = N - 1; i >= 0; i--) begin : g
    cell_xor c(.a(carry[i]), .b(d[i]), .y(carry[i+1]));
  end
  assign carry[0] = 0;
endmodule
module latch(input logic s_n, r_n, output logic q, q_n);
  assign q = ~(s_n & q_n);
  assign q_n = ~(r_n & q);
endmodule
module t;
  logic clk = 0;
  logic [47:0] d = 0;
  logic [48:0] carry;
  logic s_n = 1, r_n = 0, q, q_n;
  logic [48:0] after;
  logic [3:0] row[2], next[2];
  logic [31:0] part[4], spread[4];
  logic [255:0] words;
  int cycle = 0;
  chain u(.d, .carry);
  latch l(.s_n, .r_n, .q, .q_n);
  assign after = carry ^ {49{q}};
  // The two rows feed each other through an unpacked array.
  assign next[1] = next[0] + 1;
  assign next[0] = row[0] + 2;
  // Array elements get a default and then a value that depends on another one of them.
  always_comb begin
    for (int i = 0; i < 4; i++) spread[i] = 0;
    spread[0] = part[3] + cycle;
    spread[1] = part[0] + 1;
    spread[2] = part[1] ^ 32'h55;
    spread[3] = part[2] + 3;
  end
  always_comb begin
    for (int i = 0; i < 4; i++) part[i] = 0;
    part[0] = 7;
    part[1] = spread[1] + 1;
    part[2] = spread[2] + 1;
    part[3] = spread[3] + 1;
  end
  // Pieces wider than a word are written across word boundaries.
  assign words = {5{part[1] + cycle, 19'(cycle)}};
  always #5 clk = ~clk;
  always @(posedge clk) begin
    d <= {d[46:0], 1'b1} ^ 48'h5;
    row[0] <= next[1];
    row[1] <= next[0];
    cycle <= cycle + 1;
    if (cycle == 0) row[0] <= 0;
    if (cycle == 3) r_n <= 1;
    if (cycle == 5) s_n <= 0;
    if (cycle == 6) s_n <= 1;
    if (cycle == 9) r_n <= 0;
  end
  always @(negedge clk) begin
    for (int i = 0; i < 48; i++) if (carry[i+1] !== (carry[i] ^ d[i])) begin $display("link %0d in cycle %0d", i, cycle); $stop; end
    if (q !== (cycle >= 6 && cycle < 10) || (cycle != 6 && q_n === q)) begin $display("latch %b %b in cycle %0d", q, q_n, cycle); $stop; end
    if (after !== (carry ^ {49{q}})) $stop;
    if (cycle > 0 && row[0] !== 4'(3 * (cycle - 1))) begin $display("row %0d in cycle %0d", row[0], cycle); $stop; end
    if (spread[0] !== 97 + cycle || part[1] !== 9 || part[2] !== 93 || part[3] !== 97) begin $display("array %p %p in cycle %0d", part, spread, cycle); $stop; end
    for (int i = 0; i < 5; i++) if (words[51*i +: 51] !== {32'(9 + cycle), 19'(cycle)}) begin $display("words %h in cycle %0d", words, cycle); $stop; end
    if (cycle == 12) begin $display("SETTLE_OK"); $finish; end
  end
endmodule
