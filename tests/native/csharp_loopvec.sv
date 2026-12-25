// Unrelated bits packed into one vector, buffered and taken apart again close no loop.
module buffer #(parameter W = 4) (input logic [W-1:0] in_i, output logic [W-1:0] out_o);
  logic [W-1:0] inv;
  assign inv = ~in_i;
  assign out_o = ~inv;
endmodule
typedef struct packed { logic [7:0] a; logic [3:0] b; logic c; logic [66:0] d; } rec_t;
module stage(input rec_t in, output rec_t out, input logic [7:0] seed);
  // every field follows from another one of the input
  assign out.a = seed + 8'd3;
  assign out.b = in.a[3:0] ^ in.a[7:4];
  assign out.c = ^in.b;
  assign out.d = {in.b, 60'(in.a), in.c, in.c & in.b[0], in.b[2]};
endmodule
module relay(input rec_t in, output rec_t out);
  rec_t mid;
  assign mid = in;
  assign out = mid;
endmodule
module t;
  bit clk = 0;
  always #5 clk = !clk;
  logic [31:0] cyc = 0, sum = 0;
  logic ready, valid, busy;
  logic [7:0] seed = 1;
  logic [3:0] cnt;
  logic [11:0] pack, back;
  assign pack = {valid & seed[0], cnt, busy, 2'b10, ready, cnt[2:0]};
  buffer #(12) b (.in_i(pack), .out_o(back));
  assign cnt = seed[3:0] + 4'd3;
  assign ready = seed[4];
  assign valid = back[3] ^ back[0];     // from ready and cnt[0]
  assign busy = back[11] | back[9];     // from valid and cnt[2]
  rec_t r1, r2, r3;
  stage s (.in(r2), .out(r1), .seed);
  relay y (.in(r1), .out(r3));
  assign r2 = seed[7] ? r3 : r3 ^ 80'h0;
  always_ff @(posedge clk) begin
    cyc <= cyc + 1;
    seed <= {seed[6:0], seed[7] ^ seed[5] ^ seed[4] ^ seed[3]};
    sum <= {sum[30:0], sum[31]} ^ 32'(back) ^ r2[31:0] ^ {24'd0, r2[79:72]};
    if (cyc < 20) $display("%0d %h %h %b%b%b %h", cyc, seed, back, ready, valid, busy, r2);
    if (cyc == 3000) begin $display("sum %h", sum); $finish; end
  end
endmodule
