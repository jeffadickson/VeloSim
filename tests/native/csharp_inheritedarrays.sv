// Logic that calls a function which writes arrays of an object, some of them from its base class.
class ob10; logic [63:1] f11 = '1; int q[$]; int m[int]; int d[2]; endclass
class ob22 extends ob10; int own [3]; int s; endclass
module t; logic [1:16] w34 [12:5]; ob22 g = new; int cnt; int k = 1; logic [7:0] z [2]; logic [3:0] y;
function automatic logic [4:0] of26(input logic [3:0][2:0] a0); ob22 h27 = new; h27.f11 = h27.f11 + a0; return h27.f11[4:1]; endfunction
function automatic logic [4:0] both(input logic [3:0][2:0] a0); ob22 h27 = new; h27.s = h27.s + a0; h27.own[1] = h27.own[1] + h27.s; h27.d[0] = h27.own[1] + h27.d[0]; h27.q.push_back(3); h27.m[4]++; return h27.d[0][4:0]; endfunction
function automatic logic [7:0] keep(input int a); g.own[2] = a; g.d[1] = g.own[2] + 1; g.s = g.d[1] + 1; return g.s; endfunction
assign w34 = '{0, 0, 0, 0, 0, 0, 0, of26(k)}; assign z = '{both(k), both(k + 1)}; assign y = 4'(keep(k));
initial begin #1 $display("%h %h %h %h", w34[5], z[0], z[1], y); k = 6; #1 $display("%h %h %h %h %0d", w34[5], z[0], z[1], y, g.own[2]); $finish; end endmodule
