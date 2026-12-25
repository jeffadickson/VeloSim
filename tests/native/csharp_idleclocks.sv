// Many clocked processes whose inputs rarely change, with logic that only they read. Enough of them that the model runs each group
// only after something it reads has changed. Gated and derived clocks, asynchronous resets, memories, wide registers, temporaries,
// blocks that write a variable twice, and inputs that a process of the test bench stores at the same edge.
module unit #(parameter int ID = 0, W = 24) (input logic clk, slow, rst, en, input logic [31:0] r, output logic [W-1:0] out);
  logic gate, held; logic [W-1:0] a, b, c, next_b, next_c, step, twice, twice_early; logic [1:0] state = 2'(ID), next_state;
  logic [95:0] wide, next_wide; logic [7:0] mem [0:7]; logic [7:0] seen, picked; logic [3:0] count = 4'(ID);
  always_latch if (!clk) held = en;
  assign gate = clk & held;
  always_comb begin
    next_state = state; next_b = b;
    case (state)
      0: if (r[4:0] == 5'(ID)) next_state = 1;
      1: begin next_b = b + a; next_state = 2; end
      2: next_state = r[9] ? 3 : 2;
      default: next_state = 0;
    endcase
  end
  always_comb begin twice = a ^ W'(ID); twice_early = twice + 1; if (state[0]) twice = twice + 7; next_c = twice ^ twice_early; end
  assign next_wide = {wide[63:0], 8'(ID), next_b};
  assign step = c + W'(state);
  always_comb begin picked = 0; for (int i = 0; i < 8; i++) if (r[12:10] == 3'(i)) picked = picked ^ mem[i]; end
  always_ff @(posedge clk) state <= next_state;
  always_ff @(posedge clk or posedge rst) if (rst) begin b <= W'(ID); c <= 0; end else begin b <= next_b; if (state == 2) c <= next_c; end
  always_ff @(posedge gate) a <= a + W'(r[15:8]);
  always_ff @(posedge clk) begin logic [W-1:0] t; t = step; for (int i = 0; i < 3; i++) t = {t[W-2:0], t[W-1] ^ t[ID % W]}; if (state == 3) out <= t; end
  always_ff @(posedge clk) if (rst) wide <= 96'(ID); else if (state == 1) wide <= next_wide;
  always_ff @(posedge clk) begin if (en && state == 1) mem[r[7:5]] <= r[23:16]; if (rst) foreach (mem[i]) mem[i] <= 8'(i + ID); end
  always_ff @(negedge slow) begin seen <= picked ^ wide[71:64]; if (r[13]) count <= count + 1; end
endmodule
module t;
  logic clk = 0, slow = 0, rst = 0; always #5 clk = ~clk; always #35 slow = ~slow;
  localparam int N = 96;
  logic [31:0] r = 32'h1234567, sum = 0, fold; logic [23:0] out [0:N-1]; logic [N-1:0] en; int cyc = 0; logic busy = 0;
  for (genvar i = 0; i < N; i++) begin : u
    unit #(.ID(i)) x(.clk, .slow, .rst, .en(en[i]), .r(busy ? r : 32'h0), .out(out[i]));
  end
  always_comb begin
    fold = 0;
    foreach (out[i]) fold = {fold[30:0], fold[31]} + 32'(out[i]);
    en = '0; en[r[20:14] % N] = busy; en[r[27:21] % N] = 1;
  end
  // Stores without scheduling at the edge that the others use. They see the old value or the new one, so the test keeps `busy` steady there.
  initial begin repeat (2) @(posedge clk); #1 rst = 1; #13 rst = 0; forever begin repeat (40) @(posedge clk); #2 busy = ~busy; end end
  logic [31:0] deep = 0; logic [7:0] late = 0;
  for (genvar i = 0; i < N; i += 7) always @(posedge clk) if (cyc % N == i) deep <= deep ^ {8'(i), u[i].x.seen, u[i].x.wide[95:84], u[i].x.count};
  always_ff @(posedge clk) begin
    r <= {r[30:0], r[31] ^ r[21] ^ r[1] ^ r[0]}; cyc <= cyc + 1; late <= u[3].x.mem[r[2:0]];
    sum <= {sum[30:0], sum[31]} ^ fold ^ {24'h0, late};
    if (cyc % 1000 == 999) $display("%0d %h %h %h %h", cyc, sum, deep, out[5], u[9].x.wide);
    if (cyc == 5000) begin $display("IDLE_CLOCKS %h %h", sum, deep); $finish; end
  end
endmodule
