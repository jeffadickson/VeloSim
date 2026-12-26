module a;
  int i = 1, j = 3; logic [0:4][6:0] m = '0; 
  typedef struct packed {logic [0:4][6:0] a; logic [2:0] b;} s_t; s_t sm = '0;
  class C; logic [0:4][6:0] f = '0; logic [0:4][6:0] g = '0; logic [0:4][6:0] h = '0; logic [0:4][6:0] k = '0; s_t s = '0; logic [0:4][6:0] u [2] = '{default: '0};
    logic [0:4][0:6] w = '0; logic [4:0][0:6] x = '0; logic [0:3] y = '0; logic [0:4][6:0] z = 35'h123456789;
    function void put();
       f[0][3] = 1; g[i][j] = 1; h[i][j +: 2] = 2'd3; k[i][5:4] = 3; k[2] = 7'h55; s.a[i][j] = 1; u[1][i][j] = 1; w[i][j] = 1; x[i][j] = 1; y[i] = 1; w[i][2:3] = 2;
    endfunction
    function void show(); $display("in %h %h %h %h %b %b", z[i], z[i][j], z[i][j -: 2], z[0][3:1], z[4][0], z[1:2]); endfunction
  endclass
  C c = new, d = new; 
  initial begin c.put(); $display("%h %h %h %h %h %h %h %h %h %h", c.f, c.g, c.h, c.k, c.s, c.u[0], c.u[1], c.w, c.x, c.y); c.show();
   d.f[0][3] = 1; d.g[i][j] = 1; d.h[i][j +: 2] = 2'd3; d.k[i][5:4] = 3; d.k[2] = 7'h55; d.s.a[i][j] = 1; d.u[1][i][j] = 1; d.w[i][j] = 1; d.x[i][j] = 1; d.y[i] = 1; d.w[i][2:3] = 2;
   $display("%h %h %h %h %h %h %h %h %h %h", d.f, d.g, d.h, d.k, d.s, d.u[0], d.u[1], d.w, d.x, d.y);
   $display("%h %h %h %h %b %b", c.z[i], c.z[i][j], c.z[i][j -: 2], c.z[0][3:1], c.z[4][0], c.z[1:2]);
   m[0][3] = 1; m[i][j+:2] = 3; sm.a[i][j] = 1; $display("%h %h", m, sm);  end
endmodule
module b;
  int i = 1, j = 3; typedef enum logic [1:0] {A, B, X, D} e_t; typedef struct packed {logic [5:0] hi; logic [9:0] lo;} h_t; typedef logic [2:0] n_t;
  class C; h_t [0:2] p = '0; h_t [2:1] q = '0; e_t [0:3] e = '0; e_t [4:1] g = '0; n_t [0:3] n = '0; logic [0:1][3:2][0:4] v = '0; static logic [0:4][6:0] st = '0; rand logic [0:1][3:0] r; logic [3:0][1:0] zz; constraint c {r[0] == 4'd9; r[1] < 3; r[1] > 1;}
    function void put(); p[0].lo = 5; p[i] = '{1, 2}; q[2].hi = 7; q[1][3:0] = 9; e[1] = B; g[4] = X; g[i] = D; n[i] = 6; n[3][j-1] = 1; v[i][j][2] = 1; v[0][2] = 5'h15; st[i][j] = 1; st[0] = 7'h41; endfunction
    function void show(); $display("%h %h %h %h %h %h %h %h", p[0].lo, p[i], q[2].hi, q[1][3:0], e[1], g[4], g[i], n[i]); $display("%h %h %h %h %h", n[3][j-1], v[i][j][2], v[0][2], st[i], st[0]); endfunction
  endclass
  C c = new; int ok;
  initial begin #1 c.put(); $display("%h %h %h %h %h %h %h", c.p, c.q, c.e, c.g, c.n, c.v, C::st); c.show(); ok = c.randomize(); $display("%0d %h", ok, c.r); 
   foreach (c.v[a, b]) $write("%h ", c.v[a][b]); $display(""); end
endmodule
module c;
  int bad = 0; typedef struct packed {logic [31:0] f3; logic [7:0] f4;} s0_t;
  class C; rand logic [0:1][3:0] r; rand logic [3:0][1:0] q; rand logic [2:1][4:1] z; 
   constraint c {r[0] == 4'd9; r[1] < 3; r[1] > 1; q[2] == 2'd2; q[0][1] == 1; q[3:2] != 4'd2; z[2] == z[1] + 1; z[1][3:2] == 2'd1;} endclass
  class P #(parameter int N = 7); logic [71:0] v; function new(input s0_t n0 = 40'h1122334455, input logic [71:0] n1 = {13'sh1000, N, n0.f3[7:0], 19'(N)}); v = n1; endfunction endclass
  C c = new; int ok; P #(5) p; P p7; s0_t s = 40'haabbccddee; logic [0:1][3:0] m; logic [3:0][1:0] k;
  initial begin #2 repeat (50) begin ok = c.randomize(); if (!ok || c.r[0] != 9 || c.r[1] != 2 || c.q[2] != 2 || !c.q[0][1] || c.q[3:2] == 2 || c.z[2] !== 4'(c.z[1] + 1) || c.z[1][3:2] != 1) bad++;
    ok = std::randomize(m, k) with {m[0] == 3; m[1] > 12; k[1] == 2; k[3][0] == 1;}; if (!ok || m[0] != 3 || m[1] < 13 || k[1] != 2 || !k[3][0]) bad++; end
   $display("bad %0d", bad); p = new; p7 = new; $display("%h %h", p.v, p7.v); p = new(s); $display("%h", p.v); end
endmodule
module t;
  a a(); b b(); c c();
  initial #10 $finish;
endmodule
