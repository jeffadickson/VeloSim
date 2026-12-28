// Imports inside functions, tasks and blocks: the names count from the import to the end of the body, and hide outer ones.
package p; parameter int W = 12; parameter real R = 2.5; parameter string S = "pkg"; localparam int T [3] = '{7, 8, 9}; typedef struct packed {logic [6:0] a; logic [W-1:0] b;} s_t; typedef enum logic [3:0] {A = 3, B = 9} e_t; function automatic int h(int x); return x + W; endfunction int v = 40; parameter s_t RC = '{a: 5, b: 77}; endpackage
package q; parameter int W = 20; parameter int Z = 1; endpackage
module t #(parameter int W = 5, parameter real R = 1.5, parameter string S = "mod"); localparam int T [3] = '{1, 2, 3}; typedef struct packed {logic a; logic [2:0] b;} s_t; enum {A = 1, B = 2} me; int v = 4; localparam logic [3:0] RC = 6;
 function automatic int h(int x); return x - 1; endfunction
 function automatic int f1(int x); import p::*; return W + $bits(s_t) * 100 + int'(B) * 10000 + h(1) * 100000; endfunction
 function automatic real f2(real x); import p::*; if (W > 6) return R * x; return R; endfunction
 function automatic string f3(int x); import p::*; return {S, "!"}; endfunction
 function automatic int f4(int x); import p::*; int s = 0; foreach (T[i]) s += T[i]; return s + v + RC.b; endfunction
 function automatic int f5(int x); int s; s = W; begin import p::W; s += W * 100; begin import q::W; s += W * 10000; end s += W * 1000000; end s += W * 100000000; return s; endfunction
 function automatic int f6(input logic [W-1:0] x); logic [W-1:0] y; import p::*; logic [W-1:0] z; y = '1; z = '1; return $bits(x) + $bits(y) * 100 + z * 10000; endfunction
 function automatic int f7(int x); import p::*; case (x) A: return 30; B: return 90; default: return 0; endcase endfunction
 function automatic int f8(int x); import p::*; localparam int W = 2; return W; endfunction
 function automatic real f9(int x); import p::*; real r; begin import q::W; r = W; end return r + R + W; endfunction
 localparam C1 = f1(0), C4 = f5(0), C6 = f6(0), C7 = f7(3), C8 = f8(0); localparam real C2 = f2(2.0), C9 = f9(0); localparam string C3 = f3(0);
 logic [W-1:0] d; logic clk = 0; logic [15:0] cnt = 0;
 always @(posedge clk) begin : ff import p::*; cnt <= cnt + W; end
 always_comb begin import q::*; d = W; end
 initial begin int r; r = 0;
  $display("%0d %0d %0f %0f %s %s", f1(r), C1, f2(r + 2.0), C2, f3(r), C3); $display("%0d %0d %0d", f4(r), f5(r), C4); $display("%0d %0d", f6(r[4:0]), C6); $display("%0d %0d %0d %0d %0d", f7(r+3), C7, f7(r+9), f8(r), C8); $display("%0f %0f", f9(r), C9);
  begin import p::*; if (W == 12) begin : n1 $display("n1 %0d", W); end else begin : n2 $display("n2 %0d", W); end $display("%0f %s %0d %0d", R, S, T[1], v); v++; r = v; case (r) 41: $display("41"); default: $display("other"); endcase for (int W = 0; W < 2; W++) $display("loop %0d", W); $display("%0d", RC.b); end
  fork begin import q::*; #1 $display("fork %0d", W); end begin import p::*; #2 $display("fork %0d", W); end join
  repeat (2) begin import p::W; #1 clk = 1; #1 clk = 0; end $display("%0d %0d %0d %0d", cnt, d, v, p::v); $finish; end
endmodule
