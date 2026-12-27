// Loops that calculate several elements at once, over elements of many widths, signed and unsigned, with every operator
// that has such a form. `plain` repeats each loop with an `if`, which keeps the ordinary form. Both must agree.
module lanes #(parameter type T = logic [7:0], parameter type U = logic [7:0], parameter type R = logic [31:0], parameter int N = 8, parameter int LO = 0)
    (input logic clk, rst, input logic [31:0] x, output logic [31:0] out, output logic wrong);
  T a [LO:LO+N];
  U b [LO:LO+N];
  R sum, total, back, narrow, mixed;
  T next [LO:LO+N], other [LO:LO+N];
  U down [LO:LO+N];
  R sums [0:4];
  logic on;
  assign on = x[31] | ~x[31];

  always_comb begin
    sum = R'(3);
    for (int i = LO; i < LO + N; i++) sum += R'(a[i]) * R'(b[i]);
    total = '0;
    for (int i = LO; i < LO + N; i++) total += a[i] - b[i + 1];
    back = R'(x);
    for (int i = LO + N; i > LO; i--) back = back + (R'(a[i]) ^ ~R'(b[i - 1]));
    narrow = '1;
    for (int i = LO; i <= LO + N; i++) narrow += (a[i] & b[i]) | 5;
    mixed = '0;
    for (int i = LO; i < LO + N; i++) mixed += R'(b[i]) * R'(b[LO]) - R'($signed(x[15:0])) * R'(a[i]);
  end
  always_comb begin
    sums[0] = R'(3);
    for (int i = LO; i < LO + N; i++) if (on) sums[0] += R'(a[i]) * R'(b[i]);
    sums[1] = '0;
    for (int i = LO; i < LO + N; i++) if (on) sums[1] += a[i] - b[i + 1];
    sums[2] = R'(x);
    for (int i = LO + N; i > LO; i--) if (on) sums[2] = sums[2] + (R'(a[i]) ^ ~R'(b[i - 1]));
    sums[3] = '1;
    for (int i = LO; i <= LO + N; i++) if (on) sums[3] += (a[i] & b[i]) | 5;
    sums[4] = '0;
    for (int i = LO; i < LO + N; i++) if (on) sums[4] += R'(b[i]) * R'(b[LO]) - R'($signed(x[15:0])) * R'(a[i]);
  end

  always_ff @(posedge clk)
    if (rst) begin
      a[LO + N] <= T'(x);
      b[LO] <= U'(x * 7);
      for (int i = LO; i < LO + N; i++) a[i] <= T'(x * (i + 3) ^ (x >> i));
      for (int i = LO + 1; i <= LO + N; i++) b[i] <= U'(x * (i + 11) ^ (x >> (i + 5)));
    end else begin
      a[LO + N] <= T'(x ^ (x << 9));
      for (int i = LO; i < LO + N; i++) a[i] <= a[i + 1] + T'(x) * b[i];
      b[LO] <= U'(x >> 3);
      for (int i = LO + N; i > LO; i--) b[i] <= ~b[i - 1] - U'(a[i]);
    end
  always_ff @(posedge clk) begin
    for (int i = LO; i <= LO + N; i++) next[i] <= -(a[i] ^ T'(b[i])) + 9;
    for (int i = LO; i <= LO + N; i++) down[i] <= (b[i] | U'(a[i])) & U'(x * 5) + U'(77);
    for (int i = LO; i <= LO + N; i++) if (on) other[i] <= -(a[i] ^ T'(b[i])) + 9;
  end

  always_comb begin
    wrong = sum != sums[0] || total != sums[1] || back != sums[2] || narrow != sums[3] || mixed != sums[4];
    out = 32'(sum) ^ 32'(total) * 3 ^ 32'(back) * 5 ^ 32'(narrow) * 7 ^ 32'(mixed) * 11;
    for (int i = LO; i <= LO + N; i++) begin
      if (next[i] != other[i]) wrong = 1;
      out = {out[30:0], out[31]} ^ 32'(next[i]) ^ 32'(down[i]) * 13;
    end
  end
endmodule

module t;
  logic clk = 0, rst = 1;
  logic [31:0] x = 32'h12345678, mix = 0;
  logic [31:0] out [0:11];
  logic [11:0] wrong;
  int cycle = 0;
  lanes #(logic signed [15:0], logic signed [15:0], logic signed [39:0], 64) i0 (clk, rst, x, out[0], wrong[0]);
  lanes #(logic signed [15:0], logic signed [15:0], logic signed [31:0], 31, 2) i1 (clk, rst, x, out[1], wrong[1]);
  lanes #(logic [15:0], logic [15:0], logic [47:0], 13) i2 (clk, rst, x, out[2], wrong[2]);
  lanes #(logic [7:0], logic signed [7:0], logic [31:0], 40, 5) i3 (clk, rst, x, out[3], wrong[3]);
  lanes #(logic signed [7:0], logic signed [15:0], logic signed [63:0], 17) i4 (clk, rst, x, out[4], wrong[4]);
  lanes #(logic signed [11:0], logic [4:0], logic signed [23:0], 24) i5 (clk, rst, x, out[5], wrong[5]);
  lanes #(logic [11:0], logic [19:0], logic [39:0], 9, 1) i6 (clk, rst, x, out[6], wrong[6]);
  lanes #(logic signed [31:0], logic signed [31:0], logic signed [63:0], 10) i7 (clk, rst, x, out[7], wrong[7]);
  lanes #(logic [63:0], logic signed [63:0], logic [63:0], 8) i8 (clk, rst, x, out[8], wrong[8]);
  lanes #(logic [0:0], logic [2:0], logic [6:0], 33) i9 (clk, rst, x, out[9], wrong[9]);
  lanes #(byte, shortint, int, 15) i10 (clk, rst, x, out[10], wrong[10]);
  lanes #(logic signed [47:0], logic [7:0], logic [15:0], 16) i11 (clk, rst, x, out[11], wrong[11]);

  always #5 clk = ~clk;
  always @(negedge clk) begin
    x = {x[30:0], x[31] ^ x[21] ^ x[1] ^ x[0]} * 32'd1664525 + 32'd1013904223;
    rst <= cycle < 2 || cycle == 100;
    if (cycle > 3) begin
      for (int i = 0; i < 12; i++) mix = {mix[26:0], mix[31:27]} ^ out[i];
      if (wrong != 0) begin $display("cycle %0d: %b", cycle, wrong); $finish; end
    end
    cycle <= cycle + 1;
    if (cycle == 400) begin $display("LANES %h", mix); $finish; end
  end
endmodule
