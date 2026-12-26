// Indexes partly or wholly outside of a vector, a row or a field in four-state models: a write changes only the bits
// inside, an index with x changes nothing, and what is read outside is x (IEEE 1800-2023 11.5.1).
module csharp_outsideindexes_4state(input logic clk);
  typedef struct packed {logic [4:0] a; logic [6:0] f; logic [9:0] b;} p_t; typedef struct packed {logic [2:0][6:0] m; logic [3:0] z;} o_t;
  int n = 0; logic signed [7:0] L; logic [3:0] U; logic [2:0][6:0] m, k; p_t p, q; o_t o; logic [2:0][0:6] d; logic [2:0][99:0] w; logic [6:0] a[3]; logic [2:0][6:0] pa[2]; logic [7:0] s = 8'h5b; logic r1, r2; logic [4:0] r3;
  always @(posedge clk) begin
    n <= n + 1; s <= {s[6:0], s[7] ^ s[5] ^ s[4] ^ s[3]};
    L = 8'(n * 3 - 20); U = 4'(n * 7); if (n == 9) L = 'x;
    if (n == 0) begin m = '0; k <= '0; p = '0; q <= '0; o = '0; d = '0; w = '0; a[0] = 0; a[1] = 0; a[2] = 0; pa[0] = '0; pa[1] = '0; end else begin
    m[1][L] = s[0]; m[1][L +: 5] = s[4:0]; m[L][U] = 1; m[U][L -: 3] = 3'(s); k[1][L -: 5] <= s[7:3]; k[2][U] <= 1'bx; p.f[L] = s[2]; p.f[L +: 6] = s[5:0]; q.f[L -: 6] <= s[6:1]; q.b[U +: 4] <= 4'(s);
    o.m[L][U +: 3] = s[2:0]; o.m[1][L +: 8] = s; d[1][L +: 5] = s[4:0]; d[U][L] = 1; w[1][L * 5 +: 40] = {5{s}}; a[1][L +: 5] = s[4:0]; a[2][L -: 7] <= s[6:0]; pa[1][1][L +: 5] = s[4:0]; pa[0][L][U] <= 1; end
    r1 = m[1][U]; r2 = p.f[L]; r3 = m[1][L +: 5];
    $display("%0d %b %b %b %b %b", n, m, k, p, q, o); $display("  %b %h %b %b %b %b %b %b %b", d, w, a[0], a[1], a[2], pa[1], r1, r2, r3);
    if (n == 40) $finish;
  end
endmodule
