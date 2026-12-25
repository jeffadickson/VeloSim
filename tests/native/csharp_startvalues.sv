// Automatic variables start with their value whenever their block is entered, also in blocks that are divided
// into statements.
package startvalues_types; typedef struct packed { logic [7:0] a; logic [3:0] b; logic [99:0] w; } rec_t; typedef struct { logic [7:0] a; int n; } open_t;
  typedef enum logic [1:0] {A, B, C, D} e_t; endpackage
module startvalues_leaf #(parameter int K = 1) (input logic [15:0] c, output logic [15:0] o1, o2);
  import startvalues_types::*;
  always_comb begin automatic logic [15:0] t = c ^ 16'(K); t = t * 3; o1 = t; end
  if (K > 1) begin : g always_comb begin automatic int n = int'(c) + K; n++; n += 2; o2 = 16'(n); end end
  else begin : h always @* begin automatic int n = K; if (c[0]) n = n + 5; o2 = 16'(n); end end
endmodule
module csharp_startvalues;
  import startvalues_types::*;
  logic clk = 0; logic [15:0] c = 16'h1234; logic en = 0;
  logic [15:0] o [17]; logic [127:0] wide; rec_t r; logic [15:0] lat = 0, latl = 0; logic [15:0] ff, tk; e_t en1; logic signed [15:0] sg; real rl; int cnt;
  logic [15:0] g1 [3], g2 [3];
  for (genvar i = 0; i < 3; i++) startvalues_leaf #(i) l (c, g1[i], g2[i]);
  always_comb begin : nested
    automatic logic [15:0] x = c; o[0] = 0;
    begin automatic logic [15:0] y = x + 1; y = y ^ x; o[0] = y; x = y; end
    if (c[1]) begin automatic logic [7:0] z = x[7:0]; z = z + 1; o[0] = o[0] + z; end
    else begin automatic logic [7:0] z = 8'h11; z += 2; o[0] = o[0] - z; end
    o[1] = x;
  end
  always_comb begin
    automatic int acc = 0; automatic logic [15:0] prev = c, two = prev + 1;
    for (int i = 0; i < 4; i++) begin automatic logic [15:0] v = c >> i; automatic int k; k = k + 1; v = v + prev; prev = v; acc += int'(v) + k; end
    o[2] = 16'(acc); o[3] = prev; o[4] = two;
  end
  always_comb begin automatic logic [127:0] q = {8{c}}; q[17 +: 16] = q[3 +: 16] + 1; q = q ^ (q << 5); wide = q; end
  always_comb begin automatic rec_t s = '{a: c[7:0], b: 4'h3, w: {c, 84'(c)}}; s.a = s.a + 1; s.w[50 +: 8] = s.a; r = s; end
  always_comb begin automatic open_t s = '{c[7:0], 3}; s.n = s.n + int'(s.a); o[5] = 16'(s.n); end
  always_comb begin automatic logic [7:0] a [4] = '{c[7:0], c[15:8], 8'h1, 8'h2}; a[2] = a[2] + a[0]; a[0] = a[1]; o[6] = {a[2], a[0]}; end
  always_comb begin automatic e_t e = A; if (c[2]) e = C; if (c[3]) e = e_t'(e | 2'b01); en1 = e; end
  always_comb begin automatic logic signed [7:0] s = c[7:0]; s = s >>> 2; sg = s; end
  always_comb begin automatic real x = c; x = x * 0.5; rl = x; end
  always_comb begin automatic int u; u = u + 1; o[7] = 16'(u); end
  always_comb begin automatic int u; if (c[0]) u = 7; o[8] = 16'(u); end
  always_latch begin automatic logic [15:0] t = c; t = t + 1; if (en) lat = t; end
  always_latch if (en) begin automatic logic [15:0] t = c; t = t + 1; latl = t; end
  always @(c or en) begin automatic logic [15:0] t = c; t = t + 1; t = t << 1; o[9] = t; end
  always @(c, en) begin : counted static int s = 4; automatic int t = 1; t = t + 1; s = s + t; cnt = s; end
  always_ff @(posedge clk) begin automatic logic [15:0] t = c; t = t + 1; if (t[0]) t = t ^ 16'h55; ff <= t; end
  function automatic logic [15:0] f(input logic [15:0] x); automatic logic [15:0] t = x; t = t + 1; begin automatic int m = 3; m = m + t; return 16'(m); end endfunction
  task automatic tt(input logic [15:0] x, output logic [15:0] y); automatic logic [15:0] t = x; t = t ^ 16'hff; y = t; endtask
  always_comb begin automatic logic [15:0] t = f(c); t = t + 1; o[10] = t; end
  always_comb begin automatic logic [15:0] t = c; tt(t, t); t = t + 1; tk = t; end
  always_comb begin automatic logic [15:0] t; t = c; t = t + 1; o[11] = t; end
  always_comb begin automatic logic [15:0] t = c; { t[3:0], t[15:12] } = t[11:4]; o[12] = t; end
  always_comb begin automatic logic [15:0] t = c; case (c[1:0]) 0: t = t + 1; 1: t[3:0] = 0; default: ; endcase o[13] = t; end
  always_comb begin automatic logic [15:0] t = c; automatic int i = 0; while (i < 5) begin t = {t[14:0], t[15]}; i++; end o[14] = t; end
  always_comb begin : outer automatic logic [15:0] t = c; t = t + 2; o[15] = t; if (c[4]) disable outer; t = t + 1; o[15] = t; end
  always_comb begin automatic logic [15:0] t = c, n; n = t; t = 0; for (int i = 0; i < 16; i++) t[15 - i] = n[i]; o[16] = t; end
  logic [31:0] sum = '1;
  task automatic add(input logic [31:0] value);
    sum = {sum[26:0], sum[31:27]} ^ (value * 32'h9e37_79b1);
  endtask
  initial begin
    for (int n = 0; n < 40; n++) begin
      #1 clk = 1; en = n[1];
      #1 for (int i = 0; i < 17; i++) add(32'(o[i]));
      for (int i = 0; i < 4; i++) begin add(wide[i * 32 +: 32]); add(32'(r >> (i * 32))); end
      add({lat, latl}); add({ff, tk}); add({14'b0, en1, sg}); add(int'(rl)); add(cnt);
      for (int i = 0; i < 3; i++) add({g1[i], g2[i]});
      if (n == 0) $display("STARTS %h %h %h %h", o[0], o[2], g1[2], sum);
      clk = 0;
      #1 c = c * 16'h6255 + 16'h3619;
    end
    $display("STARTS %h %0d", sum, cnt);
    $finish;
  end
endmodule
