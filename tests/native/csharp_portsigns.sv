// A concatenation is unsigned, also with one item that is an element of an array behind an interface port (IEEE 1800-2023 11.8.1).
interface ifc; int in3 [2]; int s; logic signed [7:0] c [2]; modport mp(input in3, s, c); endinterface
module first(ifc.mp p, ifc q); int l [2]; assign l = q.in3; logic [31:0] w;
 initial begin #2
  $display("%0d %0d %0d %0d", int'({8'({p.in3[0]})}), int'({8'({q.in3[0]})}), int'({8'({l[0]})}), int'({8'({p.s})}));
  $display("%0d %0d %0d", int'({8'(p.in3[0])}), int'({p.c[0]}), int'({q.c[0]}));
  $display("%0d %0d", {p.c[0]} + 32'sd1, 16'({p.c[0]}));
  $display("%0d %0d", {p.in3[0]} < 0, {p.c[0]} == 252); $display("%0d %0d", int'({8'({q.in3[0]})}), int'(8'({p.in3[0]})));
  w = {p.c[0]}; $display("%h", w); w = 8'({p.in3[0]}); $display("%h", w); w = p.in3[0][7:0]; $display("%h", w); end endmodule
module signs; ifc i(); initial begin i.in3 = '{-4, 0}; i.s = -4; i.c = '{-4, 0}; end first u(i, i); endmodule
interface wider; int in3 [2]; logic signed [7:0] c [2][2]; endinterface
module second(wider p); typedef logic [15:0] h_t; initial begin #4
  $display("%0d %0d %0d", int'({p.in3[0] + p.in3[1]}), int'({8'(p.in3[0] + p.in3[1])}), int'({p.c[1][0]}));
  $display("%0d %0d %0d %0d", int'({-p.c[1][0]}), {p.c[1][0]} >>> 1, int'({h_t'(p.c[1][0])}), int'({p.c[1][0][3:0]}));
  $display("%0d %0d %0d", int'({p.c[1][0][7]}), int'({2{p.c[1][0]}}), {p.c[0][1] * p.c[1][0]} < 0); end endmodule
module sums; wider i(); initial begin i.in3 = '{-4, 1}; i.c = '{'{1, 2}, '{-4, 0}}; end second u(i); endmodule
interface clocked; int in3 [2]; modport mp(input in3); endinterface
module third(input logic clk, clocked.mp p); int a, b; always @(posedge clk) begin a <= 1'b0 ^ int'({8'({p.in3[0]})}); b <= int'({8'({p.in3[0]})}); end endmodule
module registers; logic clk=0; int k=0; clocked i(); assign i.in3 = '{3'(k), 0}; third u(clk, i); initial begin #5 k=4; #1 clk=1; #1 $display("%0d %0d", u.a, u.b); end endmodule
module t; signs a(); sums b(); registers c(); initial #20 $finish; endmodule
