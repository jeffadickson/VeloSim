// Counters in interfaces, written directly and through virtual interfaces, and functions of virtual interfaces
// that return wide or signed values.
`timescale 1ns/100ps
interface bi_p3 #(parameter int N = 4) (input logic ck);
  logic go = 0; logic [N-1:0] count = 0;
  always_ff @(posedge ck) if (go) count <= count + 1'b1;
endinterface
module p3;
  logic clk = 0;
  bi_p3 #(33) b[2](clk);
  always @(posedge clk) begin b[0].go <= ~b[0].go; b[1].go <= 1; end
  always #5 clk = ~clk;
  initial begin #100 $display("%0d %0d", b[0].count, b[1].count);  end
endmodule
interface bi_p4 #(parameter int N = 4) (input logic ck);
  logic go = 0; logic [N-1:0] count = 0;
  always @(posedge ck) if (go && p4.c % 4 != 3) count <= count + 1'b1;
endinterface
module p4;
  logic clk = 0; int r = 0, c = 0;
  bi_p4 #(33) b[2](clk);
  class k; virtual bi_p4 #(33) v; function void set(int x); v.count <= x; endfunction endclass
  k h;
  always @(posedge clk) begin b[0].go <= 1; b[1].go <= 1; c <= c + 1; r <= h.v.count; end
  always @(posedge clk) if (c % 4 == 3) h.set(100 + c);
  always #5 clk = ~clk;
  initial begin h = new; h.v = b[1]; #150 $display("%0d %0d %0d", b[0].count, b[1].count, r);  end
endmodule
interface bi_g1(input logic ck); logic [64:0] d = 5;
 function automatic logic signed [64:0] mix(input logic [274:0] a); return a[70:3] + d; endfunction endinterface
class dr_g1; virtual bi_g1 v; function new(virtual bi_g1 v); this.v = v; endfunction
 function logic signed [64:0] mix(input logic [274:0] a); return v.mix(a); endfunction
 function logic [99:0] mux(input logic [274:0] a); return v.mix(a) + 100'd1; endfunction
 function logic [9:0] low(input logic [274:0] a); return v.mix(a); endfunction endclass
module g1; logic clk=0; bi_g1 b[2](clk); dr_g1 h = new(b[1]); logic [274:0] x; logic [64:0] r; logic [99:0] s; virtual bi_g1 w;
 initial begin #200; x = 275'h123456789abcdef0123456789abcdef; #1 r = h.mix(x); s = h.mux(x); $display("%h %h %h", r, s, h.low(x)); w = b[0]; r = w.mix(x); s = -w.mix(x); $display("%h %h", r, s);  end endmodule
interface bi_g2(input logic ck); logic signed [4:0] d = -5;
 function automatic logic signed [4:0] mix(input logic [3:0] a); return a + d; endfunction
 function automatic real half(input int a); return a / 2.0; endfunction
 function automatic logic signed [79:0] wide(input logic signed [79:0] a, output logic signed [70:0] b); b = -a; return a - 3; endfunction endinterface
class dr_g2; virtual bi_g2 v; function new(virtual bi_g2 v); this.v = v; endfunction
 function int mix(input int a); return v.mix(a); endfunction endclass
module g2; logic clk=0; bi_g2 b[2](clk); dr_g2 h = new(b[1]); int r; logic signed [99:0] s; logic signed [70:0] o; virtual bi_g2 w; real q;
 initial begin #300; r = h.mix(1); s = h.v.mix(2); $display("%0d %0d %0d", r, s, h.v.mix(0) < 1); w = b[0]; r = w.mix(1) >>> 1; s = w.mix(2) * 100'sd3; $display("%0d %0d %0d", r, s, w.mix(4)); q = w.half(3); $display("%f", q + w.half(5)); s = w.wide(80'sd5 <<< 70, o); $display("%h %h", s, o); s = w.wide(-2, o); $display("%0d %0d", s, o);  end endmodule
module csharp_interfacecounters;
  p3 u_p3();
  p4 u_p4();
  g1 u_g1();
  g2 u_g2();
  initial #1000 $finish;
endmodule
