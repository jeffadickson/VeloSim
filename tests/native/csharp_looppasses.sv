// Requests go up a ring of stages and grants come back down through the same blocks, over wide buses. Read whole,
// every block follows from every other, so they settle in a loop. After its first pass only what follows from a
// change has to run again.
typedef struct packed { logic [127:0] data; logic valid; } req_t;
typedef struct packed { logic [31:0] sum; logic ready; } rsp_t;
module stage #(parameter int ID = 0, N = 8)(input req_t [N-1:0] up, input rsp_t [N-1:0] down, input logic [31:0] key, input logic stall,
                                            output req_t req, output rsp_t rsp);
  localparam int FROM = (ID + N - 1) % N, TO = (ID + 1) % N;
  logic [31:0] a, b, c, d;
  always_comb begin
    req = '0;
    rsp = '0;
    a = up[FROM].data[31:0]; b = up[FROM].data[63:32]; c = up[FROM].data[95:64]; d = up[FROM].data[127:96];
    if (ID == 0) begin a = key; b = ~key; c = key + 1; d = key ^ 32'h5a5a5a5a; end
    a = a + b; d = d ^ a; d = {d[15:0], d[31:16]}; c = c + d; b = b ^ c; b = {b[19:0], b[31:20]};
    a = a + b; d = d ^ a; d = {d[23:0], d[31:24]}; c = c + d; b = b ^ c; b = {b[24:0], b[31:25]};
    a = a + c; d = d ^ b; d = {d[15:0], d[31:16]}; c = c + b; b = b ^ a; b = {b[19:0], b[31:20]};
    a = a + d; d = d ^ c; d = {d[23:0], d[31:24]}; c = c + a; b = b ^ d; b = {b[24:0], b[31:25]};
    a = a + b; d = d ^ a; d = {d[15:0], d[31:16]}; c = c + d; b = b ^ c; b = {b[19:0], b[31:20]};
    a = a + b; d = d ^ a; d = {d[23:0], d[31:24]}; c = c + d; b = b ^ c; b = {b[24:0], b[31:25]};
    a = a + c; d = d ^ b; d = {d[15:0], d[31:16]}; c = c + b; b = b ^ a; b = {b[19:0], b[31:20]};
    a = a + d; d = d ^ c; d = {d[23:0], d[31:24]}; c = c + a; b = b ^ d; b = {b[24:0], b[31:25]};
    req.data = {d, c, b, a} + 128'(ID);
    req.valid = ID == 0 || up[FROM].valid;
    // The last stage grants. The grant then passes each stage that is not stalled.
    rsp.ready = !stall && (ID == N - 1 ? up[FROM].valid : down[TO].ready);
    rsp.sum = (ID == N - 1 ? 32'd0 : down[TO].sum) + (rsp.ready ? a : 32'd1);
  end
endmodule
module t;
  localparam int N = 8;
  logic clk = 0;
  logic [31:0] key = 1;
  logic [N-1:0] stall = 0;
  req_t [N-1:0] reqs;
  rsp_t [N-1:0] rsps;
  int cycle = 0;
  // From the last stage to the first, so that no order of the blocks settles both ways at once.
  for (genvar i = N - 1; i >= 0; i--) begin : g
    stage #(i, N) s(.up(reqs), .down(rsps), .key, .stall(stall[i]), .req(reqs[i]), .rsp(rsps[i]));
  end
  function automatic logic [127:0] mix(input logic [127:0] v, input int id);
    logic [31:0] a, b, c, d;
    {d, c, b, a} = v;
    for (int r = 0; r < 2; r++) begin
      a += b; d ^= a; d = {d[15:0], d[31:16]}; c += d; b ^= c; b = {b[19:0], b[31:20]};
      a += b; d ^= a; d = {d[23:0], d[31:24]}; c += d; b ^= c; b = {b[24:0], b[31:25]};
      a += c; d ^= b; d = {d[15:0], d[31:16]}; c += b; b ^= a; b = {b[19:0], b[31:20]};
      a += d; d ^= c; d = {d[23:0], d[31:24]}; c += a; b ^= d; b = {b[24:0], b[31:25]};
    end
    return {d, c, b, a} + 128'(id);
  endfunction
  always #5 clk = ~clk;
  always @(posedge clk) begin
    cycle <= cycle + 1;
    if (cycle % 3 != 2) key <= key * 32'd1664525 + 32'd1013904223;
    stall <= cycle % 4 == 1 ? N'(1 << (cycle / 4 % N)) : cycle % 4 == 3 ? N'(cycle * 37) : '0;
  end
  always @(negedge clk) begin
    automatic logic [127:0] v = {key ^ 32'h5a5a5a5a, key + 32'd1, ~key, key};
    automatic logic [31:0] first[N];
    automatic logic [31:0] sum = 0;
    automatic logic ready = 1;
    for (int i = 0; i < N; i++) begin
      v = mix(v, i);
      first[i] = v[31:0] - 32'(i);
      if (reqs[i].data !== v || !reqs[i].valid) begin $display("stage %0d in cycle %0d: %h, not %h", i, cycle, reqs[i].data, v); $stop; end
    end
    for (int i = N - 1; i >= 0; i--) begin
      ready &= !stall[i];
      sum += ready ? first[i] : 32'd1;
      if (rsps[i].ready !== ready || rsps[i].sum !== sum) begin $display("grant %0d in cycle %0d: %b %h, not %b %h", i, cycle, rsps[i].ready, rsps[i].sum, ready, sum); $stop; end
    end
    if (cycle == 60) begin $display("LOOPPASSES_OK"); $finish; end
  end
endmodule
