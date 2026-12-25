// A value made only from others of the same piece of logic changes only when one of those does, so its readers need no
// test of their own. A latch, a value that another process also writes, and one that reads a register do need theirs.
module arbiter #(parameter int N = 9)
    (input logic clk, input logic [N-1:0] req, input logic ready, output logic [N-1:0] gnt, output logic [3:0] idx, output logic any,
     output logic [N-1:0] above, output logic [15:0] tree);
  logic [3:0] last = 0, next, low, high;
  logic [N-1:0] below;
  logic none_above;
  assign above = req & ~N'((16'd2 << last) - 1);
  assign below = req & ~above;
  assign tree[15:12] = {|above[1:0], |above[3:2], |above[5:4], |above[8:6]};
  assign tree[11:10] = {|tree[15:14], |tree[13:12]};
  assign none_above = ~|tree[11:10];
  assign tree[9:0] = {10{none_above}} ^ 10'(above);
  always_comb begin
    low = 0; high = 0;
    for (int i = N - 1; i >= 0; i--) begin
      if (below[i]) low = 4'(i);
      if (above[i]) high = 4'(i);
    end
  end
  assign next = none_above ? low : high;
  assign any = |req;
  assign idx = next;
  assign gnt = any && ready ? N'(1) << next : '0;
  always_ff @(posedge clk) if (any && ready) last <= next;
endmodule

// Reads what several arbiters make, so that each arbiter has readers in other pieces of logic.
module mixer (input logic [8:0] a, b, input logic [15:0] c, d, input logic [31:0] w, output logic [31:0] out);
  logic [31:0] x;
  always_comb begin
    x = {a, b, c[13:0]} ^ w;
    for (int i = 1; i < 6; i++) x = (x * 32'd16777619) ^ {d, c} ^ (x >> (a[i+:3] + 4'(i))) ^ {23'(i), b};
  end
  assign out = x ^ (x << (d[3:0] ^ b[3:0]));
endmodule

module followtests;
  localparam int P = 24;
  bit clk;
  logic [31:0] cycle = 0;
  logic [63:0] seed = 64'h9e3779b97f4a7c15;
  logic [127:0] sum = '0;
  logic [P-1:0][8:0] req;
  logic [P-1:0][8:0] gnt, above;
  logic [P-1:0][3:0] idx;
  logic [P-1:0] any;
  logic [P-1:0][15:0] tree;
  logic [P-1:0][31:0] mixed;
  logic [31:0] all_mixed;
  logic [15:0][31:0] words;
  logic [9:0][7:0] bytes_of;
  logic [31:0] word;
  logic [7:0] one_byte;
  logic [7:0] base, held, twice, late, both;
  logic open;

  always #1 clk = ~clk;
  for (genvar p = 0; p < P; p++) begin : g_port
    assign req[p] = seed[p*2 +: 9] & seed[p+20 +: 9];
    arbiter a (.clk, .req(req[p]), .ready(seed[p+40]), .gnt(gnt[p]), .idx(idx[p]), .any(any[p]), .above(above[p]), .tree(tree[p]));
    mixer m (.a(above[p]), .b(above[(p+5)%P]), .c(tree[p]), .d(tree[(p+5)%P]), .w({8{idx[(p+3)%P]}}), .out(mixed[p]));
  end
  always_comb begin
    all_mixed = '0;
    for (int i = 0; i < P; i++) all_mixed = {all_mixed[30:0], all_mixed[31]} ^ mixed[i] ^ 32'(gnt[i]) ^ 32'(any[i]);
  end
  for (genvar i = 0; i < 16; i++) assign words[i] = seed[i*2 +: 32] ^ {4{8'(i)}};
  for (genvar i = 0; i < 10; i++) assign bytes_of[i] = seed[i*5 +: 8] + 8'(i);
  assign word = words[seed[5:2]];
  assign one_byte = bytes_of[seed[9:6]]; // elements 10 to 15 don't exist

  // Of one piece of logic: `twice` follows from `base`, `held` keeps an old value, `late` waits for a register too.
  assign base = seed[15:8] & {8{seed[20]}};
  assign open = base[0] ^ base[3];
  always_latch if (open) held = base + 8'd3;
  assign twice = base ^ {base[3:0], base[7:4]};
  assign late = twice + 8'(cycle);
  assign both[3:0] = twice[3:0];
  always_ff @(posedge clk) both[7:4] <= seed[33:30];

  always_ff @(posedge clk) begin
    cycle <= cycle + 1;
    seed  <= cycle[2:0] == 5 ? seed : {seed[62:0], seed[63] ^ seed[61] ^ seed[60] ^ seed[4]};
    sum   <= {sum[120:0], sum[127:121]} ^ 128'(all_mixed) ^
             {word, 32'(held), late, twice, both, open, 7'd0} ^ (seed[9:6] < 10 ? 128'(one_byte) << 90 : '0);
`ifndef VERILATOR // It reads something else there, which is legal too.
    if (seed[9:6] > 9 && one_byte !== '0) $display("no element %0d, but %h", seed[9:6], one_byte);
`endif
    if (cycle == 700) begin
      $display("FOLLOWTESTS %h", sum);
      $finish;
    end
  end
endmodule
