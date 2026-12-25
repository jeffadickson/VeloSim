// Checksums that give each bit as the parity of the input under a constant mask.
module crc #(parameter int D = 8, S = 32, parameter logic [S-1:0] POLY = 32'h04c11db7) (
    input logic [D-1:0] data, input logic [S-1:0] state, output logic [S-1:0] next, output logic [D-1:0] mixed);
  for (genvar n = 0; n < S; n++) begin : low
    localparam logic [31:0] K = POLY * (n * 2 + 1) ^ 32'h9e37_79b9 >> n % 13;
    localparam logic [D+S-1:0] M = {4{K}};
    wire [D+S-1:0] mask = M;
    assign next[n] = ^({data, state} & mask);
  end
  for (genvar n = 0; n < D; n++) begin : high
    localparam logic [31:0] K = POLY * (n * 2 + 77) ^ 32'h7f4a_7c15 >> n % 11;
    localparam logic [D+S-1:0] M = {4{K}};
    wire [D+S-1:0] mask = M;
    assign mixed[n] = ^(mask & {data, state});
  end
endmodule

module csharp_bitproduct;
  logic clk = 0;
  logic [63:0] r = 64'h0123_4567_89ab_cdef;
  logic [31:0] a = '1, a_next, b = '1, b_next, c = '1, c_next, hash = 0;
  logic [15:0] e = '1, e_next;
  logic [7:0] am;
  logic [39:0] bm;
  logic [11:0] cm;
  logic [69:0] em;
  crc #(8) one (.data(r[7:0]), .state(a), .next(a_next), .mixed(am));
  crc #(40) two (.data(r[47:8]), .state(b), .next(b_next), .mixed(bm));
  crc #(12) three (.data(r[20:9]), .state(c), .next(c_next), .mixed(cm));
  crc #(70, 16, 16'h1021) four (.data({r[5:0], r}), .state(e), .next(e_next), .mixed(em));
  // Bits with a gap, one that something else drives, and masks that change.
  wire [23:0] gaps;
  for (genvar i = 0; i < 24; i++) begin : some
    localparam logic [31:0] M = 32'h8421_1248 * (i + 1);
    wire [31:0] mask = M;
    wire [31:0] moving = mask ^ r[31:0];
    if (i == 10) assign gaps[i] = r[3];
    else if (i < 20) assign gaps[i] = ^(r[63:32] & mask);
    else assign gaps[i] = ^(r[63:32] & moving);
  end
  always_ff @(posedge clk) begin
    r <= {r[62:0], r[63] ^ r[62] ^ r[60] ^ r[59]};
    a <= a_next; b <= b_next; c <= c_next; e <= e_next;
    hash <= {hash[28:0], hash[31:29]} ^ a ^ b ^ c ^ 32'(e) ^ 32'(am) ^ bm[39:8] ^ 32'(bm[7:0]) ^ 32'(cm) ^ em[69:38] ^ em[40:9] ^ 32'(gaps);
  end
  initial begin
    repeat (400) #5 clk = !clk;
    $display("PRODUCTS %h %h %h %h %h", hash, a, b, c, e);
    $finish;
  end
endmodule
