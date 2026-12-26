// Defaults of constructor arguments that use parameters, earlier arguments and variables, also in implicit
// super.new() calls (IEEE 1800-2023 8.7 and 13.5.3).
`timescale 1ns/100ps
module w3; typedef struct packed {logic [7:0] a; int b;} s_t;
  class c #(int N = 2, type T = int); s_t f; T g = 3; function new(input s_t n = '{a:8'h50, b:N}, int k = N * 2); f = n; g = g + k; endfunction endclass
  typedef c #(7, logic [31:0]) d; d h; c e; initial begin #1; h = new(); e = new('{a:1, b:2}); $display("%h %h %h", h.f, h.g, e.g); end
endmodule
module w6; typedef struct packed {logic [7:0] a; int b;} s_t; typedef struct {logic [7:0] a; int b;} u_t;
  class c; s_t f; function new(input s_t n = '{a:8'h50, b:3}); f = n; endfunction endclass
  class d; int f; function new(input int n = -5 * 2 + $clog2(9)); f = n; endfunction endclass
  class e; u_t f; function new(input u_t n = '{8'h1ff, 3}); f = n; endfunction endclass
  class g; int f; localparam int Q = 4; int z = 3; static int s = 8; function new(input int n = Q + 1, m = n + 2, k = s); f = n + m + k; s++; endfunction endclass
  c h; d i; e j; g k; initial begin #2; h = new; i = new; j = new(); k = new; $display("%h %0d %p %0d", h.f, i.f, j.f, k.f); k = new(1); $display("%0d", k.f); end
endmodule
module w7; 
  class b #(int N = 3); int x; function new(input int n = N * 2, m = n + 1); x = n * 100 + m; endfunction endclass
  class d extends b#(4); int y; function new(input int q = 7); super.new(); y = q; endfunction endclass
  class e extends b#(5); int y = 2; endclass
  class f extends b#(6); int y = 2; function new(); y = 9; endfunction endclass
  class g extends b#(7); int y; function new(); super.new(.m(3)); y = 9; endfunction endclass
  class h extends b#(7); int y; function new(); super.new(2); y = 9; endfunction endclass
  d i; e j; f k; g l; h m; initial begin #3; i = new; j = new; k = new(); l = new; m = new; $display("%0d %0d %0d %0d %0d %0d", i.x, i.y, j.x, k.x, l.x, m.x); end
endmodule
module csharp_constructordefaults;
  w3 u_w3();
  w6 u_w6();
  w7 u_w7();
  initial #10 $finish;
endmodule
