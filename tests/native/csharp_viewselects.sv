// Selects of packed rows behind interfaces, classes and instances, also with ranges that do not start at 0.
typedef logic [3:0][39:0] r4_zzl; typedef logic [1:4][8:0] r9_zzl; typedef struct packed {logic [2:0] f0; r9_zzl f1;} rec_zzl; typedef rec_zzl [2:1] rr_zzl; typedef logic [1:0][3:1][4:0] r3_zzl; typedef logic [6:3] odd_zzl;
interface bi_zzl; r4_zzl x; r9_zzl y; rec_zzl w; rr_zzl z; r3_zzl c; odd_zzl o; logic [3:0][7:0] a[2]; endinterface
class cc_zzl; r4_zzl x; r9_zzl y; rec_zzl w; rr_zzl z; r3_zzl c; odd_zzl o; logic [3:0][7:0] a[2]; endclass
module t_zzl; int k = 2; logic [31:0] s; bi_zzl i(); virtual bi_zzl v = i; cc_zzl c = new;
`define T(p) \
   p.x = {40'h1234567890, 40'habcdef0123, 40'h5a5a5a5a5a, 40'h1111122222}; p.y = 36'h123456789; p.w = 39'h5123456789; p.z = {39'h5123456789, 39'h2fedcba987}; p.c = 30'h2abcdef1; p.o = 4'b1010; p.a[0] = 32'h12345678; p.a[1] = 32'h9abcdef0; \
   $display("%h %h %h %h", p.x[3], p.x[k], p.x[1][7:4], p.x[k][k]); \
   $display("%h %h %h %h", p.y[3], p.y[k], p.y[1][7:4], p.y[k][k]); \
   $display("%h %h %h %h", p.w.f1[3], p.w.f1[k], p.w.f1[1][7:4], p.w.f1[k][k]); \
   $display("%h %h %h %h", p.z[1], p.z[k], p.z[1].f1, p.z[k].f1[k]); \
   $display("%h %h %h %h %h", p.c[1], p.c[0], p.c[1][3], p.c[k-1][k], p.c[k-1][k][k+:2]); \
   $display("%h %h %h %h", p.o[3], p.o[k+2], p.o[6:5], p.o[k+1+:2]); \
   $display("%h %h %h %h", p.a[1][3], p.a[k-1][k], p.a[0][1][7:4], p.a[0][2:1]); \
   $display("%h %h", p.x[2:1], p.y[k+:2]); \
   p.x[3] = 5; p.x[k][11:4] = 7; p.y[2] = 6; p.y[k+1][k] = 1; p.w.f1[4] = 7; p.z[k].f1[k] = 9; p.z[1] = 3; p.c[1][2] = 3; p.c[0] = 77; p.o[k+3] = 1; p.a[1][3] = 8; p.a[k-2][k][3:0] = 2; \
   $display("%h %h %h %h %h %h %h %h", p.x, p.y, p.w, p.z, p.c, p.o, p.a[0], p.a[1]); \
   p.x[3] += 5; p.y[2]++; p.z[k].f1[k] <<= 1; s = p.x[3] + p.y[2]; $display("%h %h %h %h", p.x, p.y, p.z, s); \
   p.x[2:1] = 80'h123456789123456789; $display("%h %0d", p.x, $bits(p.x[1]));
 initial #0 begin `T(v) 
 `T(c)
 `T(i) end endmodule
typedef logic [3:0][39:0] r4_zzlc; typedef logic [1:4][8:0] r9_zzlc; typedef struct packed {logic [2:0] f0; r9_zzlc f1;} rec_zzlc; typedef rec_zzlc [2:1] rr_zzlc; typedef logic [1:0][3:1][4:0] r3_zzlc; typedef logic [6:3] odd_zzlc;
interface bi_zzlc; r4_zzlc x; r9_zzlc y; rec_zzlc w; rr_zzlc z; r3_zzlc c; odd_zzlc o; logic [3:0][7:0] a[2]; endinterface
class cc_zzlc; r4_zzlc x; r9_zzlc y; rec_zzlc w; rr_zzlc z; r3_zzlc c; odd_zzlc o; logic [3:0][7:0] a[2]; endclass
module t_zzlc; int k = 2; logic [31:0] s; bi_zzlc i(); virtual bi_zzlc v = i; cc_zzlc c = new;
`define T(p) \
   p.x = {40'h1234567890, 40'habcdef0123, 40'h5a5a5a5a5a, 40'h1111122222}; p.y = 36'h123456789; p.w = 39'h5123456789; p.z = {39'h5123456789, 39'h2fedcba987}; p.c = 30'h2abcdef1; p.o = 4'b1010; p.a[0] = 32'h12345678; p.a[1] = 32'h9abcdef0; \
   $display("%h %h %h %h", p.x[3], p.x[k], p.x[1][7:4], p.x[k][k]); \
   $display("%h %h %h %h", p.y[3], p.y[k], p.y[1][7:4], p.y[k][k]); \
   $display("%h %h %h %h", p.w.f1[3], p.w.f1[k], p.w.f1[1][7:4], p.w.f1[k][k]); \
   $display("%h %h %h %h", p.z[1], p.z[k], p.z[1].f1, p.z[k].f1[k]); \
   $display("%h %h %h %h %h", p.c[1], p.c[0], p.c[1][3], p.c[k-1][k], p.c[k-1][k][k+:2]); \
   $display("%h %h %h %h", p.o[3], p.o[k+2], p.o[6:5], p.o[k+1+:2]); \
   $display("%h %h %h %h", p.a[1][3], p.a[k-1][k], p.a[0][1][7:4], p.a[0][2:1]); \
   $display("%h %h", p.x[2:1], p.y[k+:2]); \
   p.x[3] = 5; p.x[k][11:4] = 7; p.y[2] = 6; p.y[k+1][k] = 1; p.w.f1[4] = 7; p.z[k].f1[k] = 9; p.z[1] = 3; p.c[1][2] = 3; p.c[0] = 77; p.o[k+3] = 1; p.a[1][3] = 8; p.a[k-2][k][3:0] = 2; \
   $display("%h %h %h %h %h %h %h %h", p.x, p.y, p.w, p.z, p.c, p.o, p.a[0], p.a[1]); \
   p.x[3] += 5; p.y[2]++; p.z[k].f1[k] <<= 1; s = p.x[3] + p.y[2]; $display("%h %h %h %h", p.x, p.y, p.z, s); \
   p.x[2:1] = 80'h123456789123456789; $display("%h %0d", p.x, $bits(p.x[1]));
 initial #20 begin 
 `T(c)
  end endmodule
typedef logic [3:0][39:0] r4_zzli; typedef logic [1:4][8:0] r9_zzli; typedef struct packed {logic [2:0] f0; r9_zzli f1;} rec_zzli; typedef rec_zzli [2:1] rr_zzli; typedef logic [1:0][3:1][4:0] r3_zzli; typedef logic [6:3] odd_zzli;
interface bi_zzli; r4_zzli x; r9_zzli y; rec_zzli w; rr_zzli z; r3_zzli c; odd_zzli o; logic [3:0][7:0] a[2]; endinterface
class cc_zzli; r4_zzli x; r9_zzli y; rec_zzli w; rr_zzli z; r3_zzli c; odd_zzli o; logic [3:0][7:0] a[2]; endclass
module t_zzli; int k = 2; logic [31:0] s; bi_zzli i(); virtual bi_zzli v = i; cc_zzli c = new;
`define T(p) \
   p.x = {40'h1234567890, 40'habcdef0123, 40'h5a5a5a5a5a, 40'h1111122222}; p.y = 36'h123456789; p.w = 39'h5123456789; p.z = {39'h5123456789, 39'h2fedcba987}; p.c = 30'h2abcdef1; p.o = 4'b1010; p.a[0] = 32'h12345678; p.a[1] = 32'h9abcdef0; \
   $display("%h %h %h %h", p.x[3], p.x[k], p.x[1][7:4], p.x[k][k]); \
   $display("%h %h %h %h", p.y[3], p.y[k], p.y[1][7:4], p.y[k][k]); \
   $display("%h %h %h %h", p.w.f1[3], p.w.f1[k], p.w.f1[1][7:4], p.w.f1[k][k]); \
   $display("%h %h %h %h", p.z[1], p.z[k], p.z[1].f1, p.z[k].f1[k]); \
   $display("%h %h %h %h %h", p.c[1], p.c[0], p.c[1][3], p.c[k-1][k], p.c[k-1][k][k+:2]); \
   $display("%h %h %h %h", p.o[3], p.o[k+2], p.o[6:5], p.o[k+1+:2]); \
   $display("%h %h %h %h", p.a[1][3], p.a[k-1][k], p.a[0][1][7:4], p.a[0][2:1]); \
   $display("%h %h", p.x[2:1], p.y[k+:2]); \
   p.x[3] = 5; p.x[k][11:4] = 7; p.y[2] = 6; p.y[k+1][k] = 1; p.w.f1[4] = 7; p.z[k].f1[k] = 9; p.z[1] = 3; p.c[1][2] = 3; p.c[0] = 77; p.o[k+3] = 1; p.a[1][3] = 8; p.a[k-2][k][3:0] = 2; \
   $display("%h %h %h %h %h %h %h %h", p.x, p.y, p.w, p.z, p.c, p.o, p.a[0], p.a[1]); \
   p.x[3] += 5; p.y[2]++; p.z[k].f1[k] <<= 1; s = p.x[3] + p.y[2]; $display("%h %h %h %h", p.x, p.y, p.z, s); \
   p.x[2:1] = 80'h123456789123456789; $display("%h %0d", p.x, $bits(p.x[1]));
 initial #40 begin `T(i) 
  end endmodule
typedef logic [3:0][39:0] r4_zzlv; typedef logic [1:4][8:0] r9_zzlv; typedef struct packed {logic [2:0] f0; r9_zzlv f1;} rec_zzlv; typedef rec_zzlv [2:1] rr_zzlv; typedef logic [1:0][3:1][4:0] r3_zzlv; typedef logic [6:3] odd_zzlv;
interface bi_zzlv; r4_zzlv x; r9_zzlv y; rec_zzlv w; rr_zzlv z; r3_zzlv c; odd_zzlv o; logic [3:0][7:0] a[2]; endinterface
class cc_zzlv; r4_zzlv x; r9_zzlv y; rec_zzlv w; rr_zzlv z; r3_zzlv c; odd_zzlv o; logic [3:0][7:0] a[2]; endclass
module t_zzlv; int k = 2; logic [31:0] s; bi_zzlv i(); virtual bi_zzlv v = i; cc_zzlv c = new;
`define T(p) \
   p.x = {40'h1234567890, 40'habcdef0123, 40'h5a5a5a5a5a, 40'h1111122222}; p.y = 36'h123456789; p.w = 39'h5123456789; p.z = {39'h5123456789, 39'h2fedcba987}; p.c = 30'h2abcdef1; p.o = 4'b1010; p.a[0] = 32'h12345678; p.a[1] = 32'h9abcdef0; \
   $display("%h %h %h %h", p.x[3], p.x[k], p.x[1][7:4], p.x[k][k]); \
   $display("%h %h %h %h", p.y[3], p.y[k], p.y[1][7:4], p.y[k][k]); \
   $display("%h %h %h %h", p.w.f1[3], p.w.f1[k], p.w.f1[1][7:4], p.w.f1[k][k]); \
   $display("%h %h %h %h", p.z[1], p.z[k], p.z[1].f1, p.z[k].f1[k]); \
   $display("%h %h %h %h %h", p.c[1], p.c[0], p.c[1][3], p.c[k-1][k], p.c[k-1][k][k+:2]); \
   $display("%h %h %h %h", p.o[3], p.o[k+2], p.o[6:5], p.o[k+1+:2]); \
   $display("%h %h %h %h", p.a[1][3], p.a[k-1][k], p.a[0][1][7:4], p.a[0][2:1]); \
   $display("%h %h", p.x[2:1], p.y[k+:2]); \
   p.x[3] = 5; p.x[k][11:4] = 7; p.y[2] = 6; p.y[k+1][k] = 1; p.w.f1[4] = 7; p.z[k].f1[k] = 9; p.z[1] = 3; p.c[1][2] = 3; p.c[0] = 77; p.o[k+3] = 1; p.a[1][3] = 8; p.a[k-2][k][3:0] = 2; \
   $display("%h %h %h %h %h %h %h %h", p.x, p.y, p.w, p.z, p.c, p.o, p.a[0], p.a[1]); \
   p.x[3] += 5; p.y[2]++; p.z[k].f1[k] <<= 1; s = p.x[3] + p.y[2]; $display("%h %h %h %h", p.x, p.y, p.z, s); \
   p.x[2:1] = 80'h123456789123456789; $display("%h %0d", p.x, $bits(p.x[1]));
 initial #60 begin `T(v) 
  end endmodule
typedef struct packed {logic [6:3] o; logic [1:4] u;} st_zzvr;
interface bi_zzvr; logic [6:3] o; logic [1:9] u; st_zzvr s; logic [70:3] w; logic [6:3] a[2]; endinterface
class cc_zzvr; logic [6:3] o; logic [1:9] u; st_zzvr s; logic [70:3] w; logic [6:3] a[2]; endclass
module t_zzvr; int k = 3; bi_zzvr i(); virtual bi_zzvr v = i; cc_zzvr c = new;
`define T(p) p.o = 4'b0110; p.u = 9'b1_0110_0101; p.s = 8'b0110_1101; p.w = 68'h123456789abcdef01; p.a[1] = 4'b1101; p.a[0] = 0; \
  $display("%b %b %b %b", p.o[3], p.o[k+1], p.o[6:5], p.o[k+1+:2]); $display("%b %b %b %b", p.u[1], p.u[k], p.u[2:5], p.u[k+1+:3]); \
  $display("%b %b %b %b %b", p.s.o[3], p.s.o[k+1], p.s.u[1], p.s.u[k], p.s.u[2:3]); $display("%b %h %h", p.w[3], p.w[k+:9], p.w[70:63]); $display("%b %b %b", p.a[1][3], p.a[1][k+1], p.a[k-2][5:4]); \
  p.o[4] = 0; p.o[k] = 1; p.u[1] = 0; p.u[k+:2] = 0; p.s.o[6] = 1; p.s.u[k-:2] = 2'b11; p.w[k+1] = 1; p.w[70] = 1; p.a[0][4] = 1; p.a[k-2][k] = 0; $display("%b %b %b %h %b %b", p.o, p.u, p.s, p.w, p.a[0], p.a[1]);
initial #80 begin `T(v)
`T(c)
`T(i) end endmodule
typedef logic [3:0][63:0] r4_zzj; typedef logic [3:0][64:0] r5_zzj; typedef logic [3:0][0:0] r1_zzj; typedef struct packed {logic [2:0] f0;} rec_zzj; typedef rec_zzj r3_zzj[4]; typedef rec_zzj p3_zzj[2:0];
interface bi_zzj; r4_zzj x; r5_zzj y; r1_zzj z; r3_zzj w; function automatic p3_zzj id(input p3_zzj a); return a; endfunction endinterface
class cc_zzj; virtual bi_zzj v; endclass
module t_zzj; int k = 5; logic s = 1; bi_zzj i(); virtual bi_zzj v = i; cc_zzj c = new; p3_zzj p;
 initial #100 begin c.v = i;
   v.x = '{4{k}}; $display("%h", v.x); 
   v.x = '{4{$signed(11'd1900)}}; $display("%h", v.x); 
   v.y = '{4{$signed(11'd1900)}}; $display("%h", v.y); 
   v.z = '{4{$signed(11'd1901)}}; $display("%h", v.z); 
   v.w = '{4{'{3}}}; $display("%h %h", v.w[0], v.w[3]); 
  
 end endmodule
typedef logic [3:0][39:0] r4_zzj2; typedef logic [3:0][64:0] r5_zzj2; typedef logic [3:0][0:0] r1_zzj2; typedef struct packed {logic [2:0] f0;} rec_zzj2; typedef rec_zzj2 r3_zzj2[4]; typedef rec_zzj2 p3_zzj2[2:0];
interface bi_zzj2; r4_zzj2 x; r5_zzj2 y; r1_zzj2 z; r3_zzj2 w; function automatic p3_zzj2 id(input p3_zzj2 a); return a; endfunction endinterface
class cc_zzj2; virtual bi_zzj2 v; endclass
module t_zzj2; int k = 5; logic s = 1; bi_zzj2 i(); virtual bi_zzj2 v = i; cc_zzj2 c = new; p3_zzj2 p;
 initial #120 begin c.v = i;
   v.x = '{4{k}}; $display("%h", v.x); 
   v.x = '{4{$signed(11'd1900)}}; $display("%h", v.x); 
   v.y = '{4{$signed(11'd1900)}}; $display("%h", v.y); 
   v.z = '{4{$signed(11'd1901)}}; $display("%h", v.z); 
   v.w = '{4{'{3}}}; $display("%h %h", v.w[0], v.w[3]); 
  
 end endmodule
module t; t_zzl zzl(); t_zzlc zzlc(); t_zzli zzli(); t_zzlv zzlv(); t_zzvr zzvr(); t_zzj zzj(); t_zzj2 zzj2(); initial #140 $finish; endmodule
