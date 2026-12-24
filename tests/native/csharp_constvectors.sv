// Constant functions and parameters that hold arrays, ascending vectors, patterns and enumerations.
// Constant functions index vectors declared with an ascending range.
package pk_f2;
  typedef logic [0:4] up_t;
  typedef logic [6:2] off_t;
endpackage
module t_f2;
  import pk_f2::*;
  function automatic int first(up_t m); for (int i = 0; i < 5; i++) if (m[i]) return i; return -1; endfunction
  function automatic int plain(logic [0:4] m); for (int i = 0; i < 5; i++) if (m[i]) return i; return -1; endfunction
  function automatic int off(off_t m); for (int i = 2; i < 7; i++) if (m[i]) return i; return -1; endfunction
  function automatic int offp(input bit [6:2] m); for (int i = 2; i < 7; i++) if (m[i]) return i; return -1; endfunction
  function automatic up_t set(int k); up_t v; v = 0; v[k] = 1; return v; endfunction
  function automatic up_t setr(int k); setr = 0; setr[k] = 1; endfunction
  function automatic logic [0:4] setp(int k); logic [0:4] v; v = 0; v[k] = 1; return v; endfunction
  function automatic off_t seto(int k); logic [6:2] v; v = 0; v[k] = 1; v[3:2] = 2'b01; return v; endfunction
  function automatic logic [1:0] part(up_t m); return m[1:2]; endfunction
  function automatic logic [1:0] ipart(logic [0:4] m, int k); return m[k +: 2]; endfunction
  function automatic up_t wpart(int k); up_t v; v = 0; v[k +: 2] = 2'b10; v[0:1] = 2'b01; return v; endfunction
  localparam a = first(5'b01000), b = plain(5'b01000), c = off(5'b01000), d = offp(5'b01000);
  localparam up_t e = set(1), f = setr(1), g = setp(1);
  localparam off_t h = seto(6);
  localparam i = part(5'b01100), j = ipart(5'b00110, 2);
  localparam up_t k = wpart(3);
  int one = 1, two = 2, three = 3, six = 6; logic [4:0] m = 5'b01000, n = 5'b01100, o = 5'b00110;
  initial begin
    #1 $display("%0d %0d %0d %0d %b %b %b %b %b %b %b", a, b, c, d, e, f, g, h, i, j, k);
    $display("%0d %0d %0d %0d %b %b %b %b %b %b %b", first(m), plain(m), off(m), offp(m), set(one), setr(one), setp(one), seto(six), part(n), ipart(o, two), wpart(three));
  end
endmodule
package pk_f3; typedef logic [0:4] up_t; typedef logic [3:0][0:7] mix_t; endpackage
module t_f3;
  import pk_f3::*;
  logic [0:4] m; // same name as formals below
  localparam up_t T [0:2] = '{5'b10000, 5'b01000, 5'b00001};
  localparam logic [7:4] O [2] = '{4'b0001, 4'b1000};
  localparam logic [0:1][0:3] P = 8'b1000_0110;
  function automatic int std(logic [4:0] m); for (int i = 0; i < 5; i++) if (m[i]) return i; return -1; endfunction
  function automatic int intm(int m); return m[1:0]; endfunction
  function automatic int arr(int k); up_t v [0:1]; v[0] = 0; v[1] = 0; v[1][k] = 1; return {v[0], v[1]}; endfunction
  function automatic int ard(int k); up_t v [0:1]; v[0] = 5'b01001; v[1] = 5'b10000; return {v[0][k], v[1][0], v[0][1:2]}; endfunction
  function automatic int tab(int i, int j); return T[i][j]; endfunction
  function automatic int tab2(int i, int j); return O[i][j]; endfunction
  function automatic int two(int i, int j); return P[i][j]; endfunction
  function automatic int loc(int i, int j); logic [1:0][0:3] v; v = 8'b1000_0110; v[0][3] = 1; return v[i][j]; endfunction
  function automatic mix_t mk(int i, int j); mix_t v; v = 0; v[i][j] = 1; return v; endfunction
  localparam a = std(5'b01000), b = intm(6), e = tab(1, 1), f = tab(2, 4), g = tab2(0, 4), h = tab2(1, 7), i = two(0, 0), j = two(1, 1), k = loc(1, 0), l = loc(0, 3);
  localparam mix_t mm = mk(1, 2);
  localparam e2 = T[1][1], f2 = O[0][4], g2 = P[1][1];
  int one = 1, two2 = 2, four = 4, seven = 7, zero = 0, three = 3;
  initial begin
    #3 $display("%0d %0d %b %b %0d %0d %0d %0d %0d %0d %0d %0d %h", a, b, 10'(arr(one)), 4'(ard(one)), e, f, g, h, i, j, k, l, mm);
    $display("%0d %0d %b %b %0d %0d %0d %0d %0d %0d %0d %0d %h", std(5'(8*one)), intm(6*one), 10'(arr(one)), 4'(ard(one)), tab(one, one), tab(two2, four), tab2(zero, four), tab2(one, seven), two(zero, zero), two(one, one), loc(one, zero), loc(zero, three), mk(one, two2));
    $display("%0d %0d %0d", e2, f2, g2);
  end
endmodule
package pk_f6; typedef logic [0:4] mask_t; typedef struct packed { logic [7:0] w; mask_t m; logic [6:3] o; logic [2:0][0:3] d; logic x; } f_t;
  typedef mask_t [0:1] pair_t;
  localparam pair_t PP = {5'b10000, 5'b01000};
endpackage
module t_f6;
  import pk_f6::*;
  function automatic f_t mk(int i, int j); f_t v; v = '0; v.m[i] = 1; v.o[j] = 1; v.o[4:3] = 2'b01; v.d[2:1] = 8'h81; v.d[0][1] = 1; v.m[3:4] = 2'b10; return v; endfunction
  function automatic logic [2:0] rd(f_t v, int i, int j); return {v.m[i], v.o[j], v.d[0][1]}; endfunction
  function automatic logic [3:0] rs(f_t v, int i); return {v.m[3:4], v.m[i +: 2]}; endfunction
  localparam f_t A = mk(0, 6);
  localparam logic [2:0] B = rd(A, 0, 6);
  localparam logic [3:0] C = rs(A, 0);
  localparam logic [1:0] D = {A.m[0], A.o[6]}, E = {PP[0][0], pk_f6::PP[1][1]};
  int i0 = 0, i6 = 6, i1 = 1; f_t v;
  initial begin
    #5 $display("%b %b %b %b %b", A, B, C, D, E);
    v = mk(i0, i6);
    $display("%b %b %b %b %b", v, rd(v, i0, i6), rs(v, i0), {v.m[i0], v.o[i6]}, {PP[i0][i0], PP[i1][i1]});
    $display("%b %b", {A.m[i0], A.o[i6], A.m[i0 +: 2]}, {pk_f6::PP[i0][i0], pk_f6::PP[i1][i1]});
  end
endmodule
// A constant function builds the array that a module parameter receives.
module leaf_h1 #(parameter int n = 1, parameter int types [0:n-1] = '{default:0})(output int sum);
  always_comb begin
    sum = 0;
    for (int i = 0; i < n; i++) sum = sum * 10 + types[i];
  end
endmodule
module mid_h1 #(parameter int w = 4, parameter int types [0:2*w-1] = '{default:0})(output int s [0:1]);
  typedef int sub_t [0:w-1];
  function sub_t pick(int y, int step);
    sub_t vec;
    for (int i = 0; i < w; i++) vec[i] = types[y*w + i] + step;
    return vec;
  endfunction
  function sub_t named(int y);
    sub_t vec;
    for (int i = 0; i < w; i++) vec[w-1-i] = types[y*w + i];
    named = vec;
  endfunction
  for (genvar y = 0; y < 2; y++) begin : g
    if (y == 0) leaf_h1 #(.n(w), .types(pick(y, 1))) u (.sum(s[y]));
    else        leaf_h1 #(.n(w), .types(named(y))) u (.sum(s[y]));
  end
endmodule
module t_h1;
  int s [0:1];
  mid_h1 #(.w(4), .types('{1,2,3,4,5,6,7,8})) m (.s(s));
  initial begin #7 $display("%0d %0d", s[0], s[1]); end
endmodule
package p_p;
 typedef enum logic [1:0] {DIS, PAR, MRG} u_t;
 typedef u_t [0:4] f_t;
 typedef f_t [0:3] o_t;
 typedef logic [0:3][0:4][31:0] r_t;
 typedef enum logic [1:0] {BEFORE, AFTER} pc_t;
 typedef struct packed { r_t R; o_t U; pc_t P; } impl_t;
 localparam impl_t A = '{ R: '{default: 0}, U: '{'{default: PAR}, '{default: MRG}, '{default: PAR}, '{default: MRG}}, P: BEFORE };
endpackage
module t_p; import p_p::*;
 localparam o_t B = '{'{default: PAR}, '{default: MRG}, '{default: PAR}, '{default: MRG}};
 localparam r_t C = '{default: 0};
 localparam impl_t D = '{R: '{default: 5}, U:B, P:AFTER};
 initial begin $display("%h", A.U); $display("%h %h %h", A, B, D); end
endmodule
module t; t_f2 i_f2(); t_f3 i_f3(); t_f6 i_f6(); t_h1 i_h1(); t_p i_p();
  initial #100 begin $display("CONSTVECTORS_OK"); $finish; end
endmodule
