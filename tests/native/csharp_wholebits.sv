// Work that one plain operation can do for a whole vector: loops that move or combine one bit at a time,
// a value repeated bit by bit, a power of two, and structures with parts that nothing drives. Next to each
// stands a case that looks alike and must stay as it is. The checksum is what every simulator must get.
// The simulator Verilator 5.050 does not see that the last bit of `seen` floats, so it prints other bits after the checksum.
typedef struct packed { logic [6:0] data; logic bad; logic [3:0] kind; } info_t;
module part #(parameter bit FULL = 1) (input logic [7:0] a, output wire info_t info);
  if (FULL) begin : g
    assign info.data = a[6:0] ^ {7{a[7]}};
    assign info.bad = a[0];
    assign info.kind = a[5:2];
  end
endmodule
module bits #(parameter int W = 8) (input logic [W-1:0] v, k, output logic [W-1:0] back, both, some, same, down);
  always_comb for (int unsigned i = 0; i < W; i++) back[i] = v[W-1-i];
  always_comb for (int i = W - 1; i >= 0; i--) both[i] = (v[i] & ~k[W-1-i]) ^ k[i];
  always_comb begin
    some = k;
    for (int i = 1; i < W - 2; i++) some[i + 1] = v[W-i-1] | k[i];
  end
  // Each bit follows from one that the loop has just written.
  always_comb begin
    same = v;
    for (int i = 0; i < W; i++) same[i] = same[W-1-i];
    for (int i = 1; i < W; i++) same[i] = same[i-1] ^ k[i];
  end
  // Every other bit only.
  always_comb begin
    down = '0;
    for (int i = 0; i < W; i += 2) down[i] = v[W-1-i];
  end
endmodule
module dut(input logic clk, input logic [159:0] v, output logic [31:0] out);
  logic [7:0] b8[5];
  logic [63:0] b64[5];
  logic [108:0] b109[5];
  logic [127:0] b128[5];
  bits #(8) x8(v[7:0], v[23:16], b8[0], b8[1], b8[2], b8[3], b8[4]);
  bits #(64) x64(v[63:0], v[127:64], b64[0], b64[1], b64[2], b64[3], b64[4]);
  bits #(109) x109(v[108:0], v[159:51], b109[0], b109[1], b109[2], b109[3], b109[4]);
  bits #(128) x128(v[127:0], v[159:32], b128[0], b128[1], b128[2], b128[3], b128[4]);
  // A range that starts elsewhere, and a loop with a clock.
  logic [0:15] up;
  logic [15:0] late;
  always_comb for (int i = 0; i < 16; i++) up[i] = v[i + 8];
  always_ff @(posedge clk) for (int i = 0; i < 16; i++) late[i] <= late[15-i] ^ v[i];
  initial late = 0;
  // Repeated values.
  logic [63:0] rep;
  logic [79:0] wide;
  assign rep = '{default: v[3] ^ v[90]};
  assign wide = {v[5], v[5], v[5], v[7:4], v[7:4], v[7:4], v[8], {30{v[9]}}, v[10], v[10], v[40:12]};
  logic [31:0] power;
  assign power = (32'd2 ** v[36:32]) + (2 ** 5'd11) - 32'(8'd2 ** v[3:0]) + (32'd3 ** v[2:0]);
  // Only the first structure is driven everywhere.
  wire info_t [2:0] infos;
  info_t picked;
  part #(1) p0(v[7:0], infos[0]);
  part #(0) p1(v[15:8], infos[1]);
  assign infos[2] = '{default: 1'b1};
  assign picked = infos[v[17:16] % 3];
  // Here an open part can be told from a zero, and two drivers share a net.
  info_t none;
  wire [3:0] seen;
  logic open, zero, wrong;
  part #(0) p2(v[31:24], none);
  assign seen[2:0] = {3{v[42]}};
  assign open = seen[3] === 1'bz;
  assign zero = seen[3] === 1'b0;
  assign wrong = seen[2] === 1'bz;
  wire [7:0] shared;
  assign shared = v[41] ? v[31:24] : 8'bz;
  assign shared = v[41] ? 8'bz : v[39:32];
  function automatic logic [31:0] fold(input logic [127:0] x);
    return (x[31:0] ^ {x[62:32], x[63]} ^ {x[93:64], x[95:94]}) + x[127:96];
  endfunction
  always_comb begin
    out = {up, late} ^ fold({power, 16'b0, rep, 16'b0}) ^ fold(128'(wide)) ^ {picked, shared, none.kind, seen[2:0], 5'b0};
    for (int i = 0; i < 5; i++) out = {out[27:0], out[31:28]} ^ {24'b0, b8[i]} ^ fold({64'b0, b64[i]}) ^ fold(128'(b109[i])) ^ fold(b128[i]);
  end
endmodule
module t;
  logic clk = 0;
  logic [159:0] v = 160'h1234_5678_9abc_def0_0fed_cba9_8765_4321_dead_beef;
  logic [31:0] out, sum = 32'h811c_9dc5;
  dut d(.*);
  initial begin
    for (int n = 0; n < 3000; n++) begin
      #5 clk = 1;
      #5 clk = 0;
      #1 sum = (sum ^ out) * 32'h0100_0193;
      v = {v[158:0], v[159] ^ v[157] ^ v[31] ^ v[0]} + 160'(n);
    end
    $display("WHOLEBITS %h %b%b%b", sum, d.open, d.zero, d.wrong);
    $finish;
  end
endmodule
