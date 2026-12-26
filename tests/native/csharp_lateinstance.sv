// Elements of arrays in instances that come later in the source, or in another top module.
module data;
  typedef struct packed { logic [3:0] hi; logic [1:0][1:0] lo; } rec_t;
  typedef struct { int n; logic [2:0][3:0] v; } open_t;
  int a[2][3]; logic [3:0][7:0] p; logic [7:0] m[2][4]; rec_t [2:0] r; rec_t s[2][2]; open_t o[2][2]; string t[2][2]; real q[2][2];
  logic [1:3][0:7] up; wire [1:0][3:0] w = 8'h5a; logic signed [1:0][7:0] sg; logic [7:0] one[4]; int offs[3:2][5:7];
  if (1) begin : g logic [3:0][3:0] n; int d[2][2]; end
endmodule
module user;
  int i = 1, sum = 0; genvar k;
  wire [7:0] c = top.d.p[2]; wire [11:0] cat = {top.d.p[1], top.d.w[1]}; logic [7:0] comb; logic [3:0] lane[4];
  for (k = 0; k < 4; k++) begin : loop assign lane[k] = top.d.p[k][3:0]; end
  always_comb comb = top.d.m[1][i] + 1;
  function int f(int x, int y); return top.d.a[x][y]; endfunction
  initial begin
    for (int x = 0; x < 2; x++) for (int y = 0; y < 3; y++) top.d.a[x][y] = 10 * x + y;
    for (int x = 0; x < 2; x++) for (int y = 0; y < 4; y++) top.d.m[x][y] = 8'(16 * x + y);
    top.d.p = 32'h12345678; top.d.p[3][7] = 1; top.d.p[0][i +: 3] = 0; top.d.r = '0; top.d.r[2].hi = 4'h9; top.d.r[1].lo[1] = 2'b10;
    top.d.s[1][0] = 8'hc6; top.d.s[1][i].lo[0] = 3; top.d.o[1][1].n = 77; top.d.o[1][1].v[2] = 4'he; top.d.t[1][0] = "late"; top.d.q[0][1] = 2.5;
    top.d.up[3][0:3] = 4'h7; top.d.sg[1] = -3; top.d.one[3] = 8'h3f; top.d.offs[3][6] = 36; top.d.g.n[2] = 5; top.d.g.d[1][1] = 11; top.d.m[1][2] <= 8'hf0;
    #1 for (int x = 0; x < 2; x++) for (int y = 0; y < 3; y++) sum += f(x, y);
    $display("%0d %h %h %h %0d", sum, c, cat, comb, top.d.a[1][2]);
    $display("%h %h %h %h", lane[0], lane[3], top.d.p, top.d.m[1][2]);
    $display("%h %h %h %b", top.d.r, top.d.r[2].hi, top.d.s[1][0], top.d.s[1][1].lo[0]);
    $display("%0d %h %s %.1f %0d", top.d.o[1][1].n, top.d.o[1][1].v[2], top.d.t[1][0], top.d.q[0][1], top.d.t[1][0].len());
    $display("%h %h %h %h %0d", top.d.up[3], top.d.sg[1], top.d.one[3], top.d.one[3][3:0], top.d.offs[3][6]);
    $display("%h %0d %0d %0d", top.d.g.n[2], top.d.g.d[1][1], $bits(top.d.p[1]), top.d.a[i][0] + top.d.a[0][i]);
    top.d.a[i][0]++; top.d.a[0][1] += 5; $display("%0d %0d %0d", top.d.a[1][0], top.d.a[0][1], top.d.p[1] > 8'h55);
    force top.d.a[0][2] = 5; #1 $display("%0d", top.d.a[0][2]); $finish;
  end
endmodule
module top;
`ifdef EARLY
  data d(); user u();
`else
  user u(); data d();
`endif
endmodule
