// Constant arrays of named types, also wide ones and with several dimensions, and loops over them.
package p; typedef logic [69:0] w_t[0:1]; typedef int m_t[2][3]; typedef logic signed [2:0][39:0] r_t[3:1]; typedef enum logic [2:0] {A=1,B=5} e; typedef e e_t[2]; typedef byte b_t[3];
 localparam w_t PW = '{70'h3_0000_0000_0000_0001, 7}; localparam m_t PM = '{'{1,2,3},'{4,5,-6}}; endpackage
module s import p::*; #(parameter w_t W = '{1,2}, parameter m_t M = '{default:9}, parameter int D = 1) (); initial #D $display("%h %h %0d %0d", W[0], W[1], M[0][0], M[1][2]); endmodule
module values; import p::*;
  typedef logic signed [69:0] wide_t[0:1]; localparam wide_t x = '{0: {12'h800, 16'sd1, 12'hfff, 16'sd65535}, 1: ((^1'd1) != (~5'd10))}; localparam wide_t z = '{-5, 6}, c = z; localparam wide_t d = '{default: -1};
  localparam r_t R = '{{40'd1,40'd2,40'd3},{40'd4,40'd5,40'd6},120'd7}; localparam e_t E = '{B, A}; localparam b_t BB = '{-1, 2, "c"}; localparam w_t W2 = PW;
  localparam m_t M2 = PM; localparam logic [99:0] sum = z[0] + R[3][1]; int i = 1, j = 2; wide_t v;
  s u0(); s #(.W(PW), .M(PM), .D(2)) u1(); s #(W2, M2, 3) u2();
  initial begin $display("%h %h %0d %0d %0d", x[0], x[i], z[0], c[i], d[1]); $display("%h %h %h %h", R[3], R[i+1][j], R[1], R[3][1]);
    $display("%0d %0d %0d %0d %h", E[i], E[0], BB[i-1], BB[2], W2[0]); $display("%0d %0d %0d %h", M2[i][j], M2[0][1], PM[i][0], sum); v = z; $display("%0d %0d %0d", v[0], $size(M2, 2), v == z);
    foreach (M2[a,b]) $write("%0d ", M2[a][b]); $display; end
endmodule
package q; localparam int Q[3] = '{7,8,9}; localparam int T[2][3] = '{'{1,2,3},'{4,5,6}}; endpackage
module loops; import q::*; typedef int three_t[3]; localparam three_t P = '{1,2,3}; localparam int D[4] = '{4,5,6,7}; localparam int E[2][2] = '{'{1,2},'{3,4}}; typedef logic [3:1] v_t[5:2]; localparam v_t V = '{1,2,3,4};
  localparam logic [2:0] PV = 5; typedef logic [2:1][3:0] w_t[1:2]; localparam w_t W = '{8'h12, 8'h34}; typedef struct packed {logic [2:0] a; logic b;} sp; typedef sp s_t[2]; localparam s_t S = '{'{3,1},'{2,0}}; typedef logic [0:4] a_t[2]; localparam a_t A = '{5'b10000, 5'b01000}; 
  initial #10 begin foreach (P[i]) $write("%0d ", P[i]); foreach (D[i]) $write("%0d ", D[i]); foreach (E[i,k]) $write("%0d ", E[i][k]); foreach (E[i]) $write("%0d ", E[i][1]); $display;
   foreach (Q[i]) $write("%0d ", Q[i]); foreach (T[i,k]) $write("%0d ", T[i][k]); foreach (V[i]) $write("%0d:%0d%b ", i, V[i], V[i][1]); foreach (PV[i]) $write("%b", PV[i]); foreach (W[i,k]) $write("%h ", W[i][k]); foreach (S[i]) $write("%0d ", S[i].a); foreach (A[i]) $write("%b%b ", A[i][0], A[i][1]); $display; end
endmodule
module t; values v(); loops l(); initial #20 $finish; endmodule
