// A module's own names go before single imports, and those before package::*. A package gives its own names and its exports.
package c; parameter int W = 3; parameter int X = 4; typedef logic [6:0] t_t; function automatic int f(int x); return x + 1; endfunction int v = 1; typedef enum {A = 5} e_t; endpackage
package a; parameter int W = 21; typedef logic [1:0] t_t; function automatic int f(int x); return x + 2; endfunction endpackage
module m1; import a::W; import a::t_t; import a::f; import c::*; int r = 1; initial #1 $display("m1 %0d %0d %0d %0d %0d", W, $bits(t_t), f(r), f(1), X); endmodule
module m2; localparam int W = 8; typedef logic [3:0] t_t; function automatic int f(int x); return x + 3; endfunction int v = 9; localparam A = 6; import c::*; int r = 1; localparam Z = f(1) + W; initial #2 $display("m2 %0d %0d %0d %0d %0d %0d %0d", W, $bits(t_t), f(r), Z, X, v, A); endmodule
package b; localparam int W = 8; typedef logic [3:0] t_t; import c::*; localparam Y = W + $bits(t_t); endpackage
module m3; import a::W; import a::f; if (1) begin : g localparam W = 7; import c::*; int r = 1; initial #3 $display("m3 %0d %0d %0d %0d", W, f(r), b::W, b::Y); end endmodule
package c2; parameter int W = 3; parameter int V = 33; typedef logic [6:0] t_t; typedef enum {E1 = 4, E2} e_t; function automatic int f(int x); return W + x; endfunction endpackage
package a2; parameter int W = 21; parameter int V = 22; typedef logic [1:0] t_t; function automatic int f(int x); return W * 2 + x; endfunction endpackage
package b2; import c2::*; parameter int N = W * 2; typedef t_t [1:0] tt_t; function automatic int bf(int x); return W + V + f(x) + $bits(t_t); endfunction typedef struct packed {t_t x; e_t e;} s_t; endpackage
package d; import c2::*; export c2::W; export c2::f; parameter int Q = V; export c2::e_t; export c2::E2; endpackage
package e; import c2::*; import a2::t_t; export *::*; parameter int V = 5; parameter int U = W; endpackage
package g; import d::*; parameter int M = W; export d::*; endpackage
module x1; import a2::*; import b2::*; initial #5 $display("x1 %0d %0d %0d %0d %0d %0d %0d", W, V, $bits(t_t), f(1), N, bf(0), $bits(s_t)); endmodule
module x2; import d::*; initial #6 $display("x2 %0d %0d %0d %0d", W, f(1), Q, E2); endmodule
module x3; import e::*; initial #7 $display("x3 %0d %0d %0d %0d %0d %0d", W, V, U, $bits(t_t), f(1), e::W); endmodule
module x4; import g::*; initial #8 $display("x4 %0d %0d", W, M); endmodule
module t; m1 m1(); m2 m2(); m3 m3(); int r = 1; initial begin : k import a::f; import a::W; import c::*; #4 $display("k %0d %0d %0d", f(r), W, X); end
  x1 x1(); x2 x2(); x3 x3(); x4 x4(); initial #9 $finish; endmodule
