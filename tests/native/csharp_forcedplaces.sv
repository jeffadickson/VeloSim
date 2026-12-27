// Forces of array elements, reals and fields of structures follow their expressions until a release.
// Fields: Verilator 5.050 writes beside them, so their values were worked out by hand.
interface bus; logic [7:0] d; logic [7:0] m[2]; modport p(input d); endinterface
module sub(input logic [7:0] i, output logic [7:0] o); logic [7:0] mem[4]; assign o = mem[1] ^ i; always_comb for (int k = 0; k < 4; k++) mem[k] = i + 8'(k); endmodule
module t;
  typedef struct {real r; shortreal s; logic [7:0] q[2]; int a;} s_t; s_t u, v[2]; bus b(); logic clk = 0; int n = 0; logic [7:0] i = 1, o, rr[4]; logic [7:0] big[600];
  sub d(.i, .o); wire [7:0] z = d.mem[1] + b.m[1]; logic [7:0] seen; always_comb seen = big[37] + 1;
  always_ff @(posedge clk) begin n <= n + 1; big[n % 40 + 5] <= 8'(n); rr[n[1:0]] <= 8'(n * 5); b.m[1] <= 8'(n); u.a <= n; v[1].r <= n; u.q[1] <= 8'(n * 3); end
  always @(posedge clk) begin
    if (n == 3) begin force d.mem[1] = 8'(n + 1); force b.m[1] = o + 8'd1; force big[37] = n[7:0]; force rr[2] = rr[1] + 8'd1; force u.r = n * 1.5; force v[1].s = n * 0.25; end
    if (n == 5) begin force v[1].r = u.r + 1.0; force u.q[1] = rr[2]; force u.a = n; end
    if (n == 9) begin release b.m[1]; release u.a; end
    if (n == 12) begin release big[37]; release rr[2]; release u.r; release v[1].r; release u.q[1]; release v[1].s; end
  end
  initial begin u.r = 0; u.s = 0; u.a = 0; u.q[0] = 0; u.q[1] = 0; v[0].r = 0; v[1].r = 0; v[1].s = 0; for (int k = 0; k < 600; k++) big[k] = 0; for (int k = 0; k < 4; k++) rr[k] = 8'(k); b.m[1] = 0;
    repeat (16) begin #5 clk = 1; #3 $display("%0d %h %h %h %h | %h %h | %h | %g %g %g %h %0d", n, d.mem[1], o, z, b.m[1], big[37], seen, rr[2], u.r, v[1].r, v[1].s, u.q[1], u.a); #2 clk = 0; end $finish; end
endmodule
