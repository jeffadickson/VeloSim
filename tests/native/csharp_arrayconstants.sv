// Elements of constant arrays, and of array arguments of functions that are calculated while building, that are packed arrays or structures.
typedef struct packed {logic [7:0] a; byte b; bit signed [7:0] c;} s_t; typedef s_t [2:0] p_t; typedef p_t u_t [0:1]; typedef logic [2:0][7:0] v_t; typedef v_t w_t [2]; typedef u_t uu_t [2];
module sub #(parameter u_t Q = '{2{'{0, 0, 0}}}); initial #1 $display("sub %h %h %h", Q[0], Q[1], Q[1][2].a); endmodule
module repeated; localparam u_t P = '{'{7'sh79, 0, '0}, '{'{1, 2, 3}, '{default: 5}, 24'h7}}; localparam u_t D = '{default: '{default: '{a: 1, b: 2, c: -3}}};
 localparam p_t E [2] = '{2{'{7'sh79, 0, '0}}}; localparam w_t W = '{2{'{1, 2, 7'sh79}}}; localparam v_t X [2] = '{'{1, 2, 3}, '{default: 9}};
 localparam s_t [2:0] F [1:0] = '{1: '{1, 2, 3}, 0: '{2: 7, default: '1}}; localparam logic [2:0][7:0] G [2] = '{2{'{1, 2, 7'sh79}}};
 localparam u_t K = '{0: '{3{24'h1}}, default: '{0, 1, 2}};
 sub b(); var u_t R = '{2{'{7'sh79, 0, '0}}};
 initial begin #2 $display("%h %h", P[0], P[1]); $display("%h %h", D[0], D[1][2].c); $display("%h %h", E[0], E[1]); $display("%h %h", W[0], X[0]); $display("%h %h", X[1], F[1]); $display("%h %h", F[0], G[1]); $display("%h %h", R[0], R[1]); $display("%h %h", K[0], K[1]); end endmodule
module arguments;
  typedef int i2_t [2];
  typedef struct packed {logic [7:0] a; byte b;} s_t;
  typedef s_t [2:0] p_t;
  typedef logic [1:0][3:0] n_t;
int k = 3;
function automatic int al(input i2_t a); return a[1]; endfunction
function automatic int am(input int a [2][1:0]); return a[1][0] * 10 + a[0][1]; endfunction
function automatic int an(input i2_t a [2]); return a[1][0] * 10 + a[0][1]; endfunction
function automatic int ap(input n_t a [1:0], input int s); return a[1][0] * 100 + a[0][1] + s; endfunction
function automatic int aq(input int a [2], input int b [2] = '{8, 9}); return a[0] + b[1]; endfunction
function automatic logic [47:0] pv(input int z); p_t v [2] = '{'{1, 2, 3}, '{4, 5, 6}}; return v[1]; endfunction
localparam int M = am('{'{1, 2}, '{3, 4}}), P = ap('{'{1, 2}, '{3, 4}}, 5), D = am('{default: 7}); localparam p_t E [2] = '{2{'{7'sh79, 0, '0}}}; localparam p_t F [2] = '{'{default: 5}, 48'h9};
initial begin #4 $display("%0d %0d %0d", M, P, D); $display("%0d %0d", al('{3, 4}), al('{k, k + 1})); $display("%0d %0d", am('{'{1, 2}, '{3, 4}}), am('{'{1, k}, '{3, 4}}));
 $display("%0d %0d", an('{'{1, 2}, '{3, 4}}), an('{'{1, k}, '{3, 4}})); $display("%0d %0d", aq('{3, 4}), aq('{3, 4}, '{1, 2})); $display("%h", pv(1));
 $display("%h %h %h", E[1], E[0][2].a, F[0][1]); for (int i = 0; i < 2; i++) $display("%h %h", E[i][1].b, F[i]); $display("%h", F[0][k - 1].a); end endmodule
module selects;
  typedef struct packed {logic [7:0] a; byte b;} s_t;
  typedef s_t [2:0] p_t;
int k = 1; localparam p_t F [2] = '{48'h010203040506, 48'h9}; localparam logic [2:0][15:0] G [2] = '{48'h010203040506, 48'h9}; localparam s_t [2:0] H [2] = '{48'h010203040506, 48'h9};
initial begin #6 $display("%h %h %h %h", F[0], F[0][1], F[0][2].a, F[0][1].b); $display("%h %h", G[0][1], G[0][2][3:0]); $display("%h %h %h", H[0][1], H[0][2].a, H[0][2:1]); $display("%h %h", F[k-1][1], F[0][k].a); end endmodule
module records;
  typedef struct packed {logic [11:0] f0; bit [32:0] f1;} in_t;
  typedef struct packed {in_t f0; in_t f1;} s_t;
  typedef int i2_t [2];
int k = 0; s_t r [2];
function automatic s_t ar(input s_t a [2]); return a[1]; endfunction
function automatic int ai(input int a [2]); return a[1]; endfunction
function automatic int an(input i2_t a); return a[1]; endfunction
function automatic s_t av(input s_t a [2]); if (k == 9) return 0; return a[1]; endfunction
initial begin #8 $display("%h", ar('{default: '{default: 1'b1}})); $display("%h", ar('{'{1, 2}, '{'{1, 2}, 0}})); $display("%h", ar('{0, 5})); $display("%0d %0d %0d", ai('{3, 4}), ai('{default: 7}), an('{5, 6}));
 $display("%h %h", av('{default: '{default: 1'b1}}), av('{0, 5})); r = '{default: '{default: 1'b1}}; $display("%h %h", ar(r), r[1]); $display("%h", av('{0, '{'{k, 2}, 0}})); end endmodule
module t;
  repeated a(); arguments b(); selects c(); records d();
  localparam int A[16] = '{-11,2,3,4,5,6,7,8,9,10,11,12,13,14,15,-99};
  localparam bit signed [7:0] B[9:-6] = '{-7,2,3,4,5,6,7,8,9,10,11,12,13,14,15,-9};
  localparam int big[1025] = '{1024: -23, default: 0};
  int i = 1;
  int first = A[i];
  initial begin
    #10;
    $display("initial %0d %0d", first, big[i+1023]);
    $display("lookup %0d", A[i++]);
    $display("next %0d %0d", i, A[i]);
    i = 15;
    $display("last %0d %0d", A[i]+1, A[15]);
    i = -6;
    $display("bounds %0d %0d %0d %0d", B[i]+1, B[i+15]+1, B[i-1], B[i+16]);
    $display("outside %0d %0d", A[i], A[i+22]);
    #10 $finish;
  end
endmodule
