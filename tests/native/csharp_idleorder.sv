// Units with registers of many sizes and readers, of which one works at a time. A commit takes over only the memory of the units that
// ran, from the first register of each to its last, so it has to count them in the order in which they are stored.
module unit #(parameter int ID = 0) (input logic clk, input logic [31:0] r, output logic [31:0] out);
  logic [63:0] a0 = 0, a1 = 0, a2 = 0, a3 = 0, x0 = 0, x1 = 0; logic [47:0] a4 = 0, a5 = 0; logic [31:0] b0 = 0, b1 = 0, b2 = 0, b3 = 0, x2 = 0, x3 = 0;
  logic [15:0] b4 = 0, b5 = 0; logic [7:0] c0 = 0, c1 = 0, c2 = 0; logic c3 = 0, c4 = 0, c5 = 0, x4 = 0, x5 = 0;
  // Enough with the same readers to fill several blocks
  logic [63:0] p0 = 0, p1 = 0, p2 = 0, p3 = 0, p4 = 0, p5 = 0, p6 = 0, p7 = 0, p8 = 0, p9 = 0, p10 = 0, p11 = 0;
  logic [63:0] q0 = 0, q1 = 0, q2 = 0, q3 = 0, q4 = 0, q5 = 0, q6 = 0, q7 = 0, q8 = 0, q9 = 0, q10 = 0, q11 = 0;
  always_ff @(posedge clk) if (r[0]) begin
    a0 <= {r, r} ^ a1; a1 <= a0 + 64'(r) + 64'(ID); a2 <= {a1[31:0], r}; a3 <= a2 ^ a0; a4 <= 48'(a3) + 48'(r); a5 <= a4 ^ 48'(a1);
    b0 <= r ^ b1; b1 <= b0 + r; b2 <= b1 ^ 32'(a0); b3 <= b2 + 1; b4 <= 16'(b3); b5 <= b4 ^ r[15:0];
    c0 <= r[15:8]; c1 <= c0 ^ r[7:0]; c2 <= c1 + c0; c3 <= r[9]; c4 <= c3 ^ r[8]; c5 <= c4;
    p0 <= {r, a1[31:0]}; p1 <= p0 + 1; p2 <= p1 + 2; p3 <= p2 + 3; p4 <= p3 + 4; p5 <= p4 + 5; p6 <= p5 + 6; p7 <= p6 + 7; p8 <= p7 + 8; p9 <= p8 + 9; p10 <= p9 + 10; p11 <= p10 + 11;
    q0 <= p0 ^ p3; q1 <= p1 ^ p8; q2 <= p2 ^ p1; q3 <= p3 ^ p6; q4 <= p4 ^ p11; q5 <= p5 ^ p4; q6 <= p6 ^ p9; q7 <= p7 ^ p2; q8 <= p8 ^ p7; q9 <= p9 ^ p0; q10 <= p10 ^ p5; q11 <= p11 ^ p10;
    x0 <= a5[31:0] * r; x1 <= x0 ^ a2; x2 <= b5 * r; x3 <= x2 ^ b3; x4 <= ^x1; x5 <= x4 ^ c5;
  end
  assign out = r ^ a0[31:0] ^ a5[31:0] ^ x0[63:32] ^ x3 ^ b1 ^ {29'h0, x4, x5, c3} ^ {c0, c1, c2, 7'h0, c4}
    ^ q0[31:0] ^ q1[32:1] ^ q2[33:2] ^ q3[34:3] ^ q4[35:4] ^ q5[36:5] ^ q6[37:6] ^ q7[38:7] ^ q8[39:8] ^ q9[40:9] ^ q10[41:10] ^ q11[42:11];
endmodule
module t;
  localparam int N = 48;
  logic clk = 0; always #5 clk = ~clk;
  logic [31:0] r = 32'h89abcdef, odd = 0, sum = 0, all, out [0:N-1]; int cyc = 0;
  for (genvar i = 0; i < N; i++) begin : u
    logic [31:0] in; assign in = cyc[8:3] == 6'(i) ? r ^ odd | 1 : 0;
    unit #(.ID(i)) x(.clk, .r(in), .out(out[i]));
  end
  always_comb begin all = 0; foreach (out[i]) all = {all[30:0], all[31]} ^ out[i]; end
  always_ff @(negedge clk) begin odd <= r + 32'h10; if (cyc < 0) $display("never"); end
  always_ff @(posedge clk) begin
    r <= {r[30:0], r[31] ^ r[21] ^ r[1] ^ r[0]}; cyc <= cyc + 1; sum <= {sum[30:0], sum[31]} ^ all;
    if (cyc == 3000) begin $display("IDLE_ORDER %h %h", sum, u[5].x.x1); $finish; end
  end
endmodule
