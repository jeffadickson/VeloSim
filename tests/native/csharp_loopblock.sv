// Blocks that set unrelated fields and bits, and a state machine with a checked case.
typedef struct packed { logic [7:0] data; logic [2:0] tag; logic valid; logic ready; logic [39:0] more; } bus_t;
module left(input logic [2:0] state, input bus_t in, output bus_t out, output logic [3:0] lamps);
  logic advance;
  always_comb begin
    out = '0;
    lamps = 4'h0;
    advance = 1'b0;
    out.tag = state;
    unique case (state)
      3'd0: begin out.valid = 1'b1; lamps[0] = in.ready; end
      3'd1: begin
        advance = in.ready & in.data[0];
        out.valid = 1'b1;
        if (advance) begin out.data = 8'h5a; lamps[1] = 1'b1; end
      end
      3'd2, 3'd3: begin out.more = {in.data, in.tag, 29'h1234}; out.data[3:0] = in.tag + 3'd1; end
      default: begin
        for (int i = 0; i < 4; i++) begin lamps[i] = in.more[i] ^ in.data[i + 1]; out.more[i * 2] = in.tag[i % 3]; end
        out.valid = ^state;
      end
    endcase
    if (in.data == 8'h11) out.data = 8'h22;
  end
endmodule
module right(input logic [7:0] seed, input bus_t in, output bus_t out);
  logic [7:0] tmp;
  always_comb begin
    tmp = seed ^ 8'h0f;
    {out.data[7:4], out.more, out.ready, out.valid} = {tmp[3:0], in.more[19:0], in.more[39:20], in.valid & seed[1], in.valid};
    out.data[3:0] = in.valid ? tmp[7:4] : 4'({in.tag, 1'b1});
    out.tag = '1;
    if (in.valid) out.tag[1] = tmp[2];
  end
endmodule
module t;
  bit clk = 0;
  always #5 clk = !clk;
  logic [31:0] cyc = 0;
  logic [63:0] sum = 0;
  logic [7:0] seed = 1;
  logic [3:0] lamps;
  bus_t a, b, c;
  left l (.state(seed[2:0]), .in(b), .out(a), .lamps);
  always_comb c = a;
  right r (.seed, .in(c), .out(b));
  always_ff @(posedge clk) begin
    cyc <= cyc + 1;
    seed <= {seed[6:0], seed[7] ^ seed[5] ^ seed[4] ^ seed[3]};
    sum <= {sum[62:0], sum[63]} ^ 64'(a) ^ {b, 11'd0} ^ 64'(lamps);
    if (cyc < 40) $display("%0d %h %h %h %h", cyc, seed, a, b, lamps);
    if (cyc == 3000) begin $display("sum %h", sum); $finish; end
  end
endmodule
