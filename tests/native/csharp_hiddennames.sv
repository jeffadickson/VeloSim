// A name of an inner scope hides the outer one, whatever kinds the two are.
package p; parameter int P = 7; parameter string S = "pkg"; enum {A = 3, B} x; endpackage
module t #(parameter W = 5, parameter real R = 1.5, parameter string S = "mod", parameter logic [1:0][7:0] D = 16'h1234); import p::*; localparam int T [2] = '{5, 6}; int r = 0; enum {E = 9, F} en; int v = 77; logic [7:0] arr [4];
 function automatic int f(int x); int s = 0; begin localparam int E = 2; s = E; end begin localparam string W = "ab"; s += W.len() * 10; end begin localparam logic [7:0] D = 8'hf0; s += D[4] * 100; end begin localparam v = 4; s += v * 1000; end return s; endfunction
 function automatic int g(int x); int s; begin int W; W = x + 1; s = W; end begin enum {W = 8, R = 9} q; q = W; s += q * 10 + R * 100; end begin automatic string S = "xyz"; s += S.len() * 10000; end return s; endfunction
 function automatic int h(int W); logic [3:0] E; E = W; return E + W * 100; endfunction
 initial begin : k real T; int S; localparam int arr = 3; T = 2.5; S = 4; $display("%0d %0d %0d", f(r), g(r), h(r + 3)); $display("%f %0d %0d %0d", T, S, arr, D[1]); for (int W = 0; W < 2; W++) $display("%0d", W); begin int A; A = 5; $display("%0d %0d %0d", A, B, P); end begin localparam real W = 2.25; localparam R = 6; $display("%f %0d", W, R); end $finish; end
 if (1) begin : g1 localparam E = 1; logic [E:0] z; string W; localparam string R = "gen"; initial begin W = "w"; $display("%0d %s %s %0d", $bits(z), W, R, E); end end
endmodule
