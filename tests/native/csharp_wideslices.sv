// Parts of arrays whose elements have more than 64 bits.
typedef struct packed {logic [79:0] f0; logic [7:0] f1;} rec_t;
module part(input logic [7:0] i, output rec_t o [3]);
  rec_t w [4];
  assign o = w[1:3];
  assign w = '{i, '{f0:i, f1:3}, i, 7};
endmodule
module top;
  logic [99:0] a [4], b [3], c [3], d [0:4], q [2:0], two [4][2], some [3][2], dyn [], par [1:0]; rec_t o [0:2];
  logic clk = 0; logic [7:0] i = 5; int sel = 1;
  part u(.i(i), .o(o));
  assign b = a[1:3]; assign some = two[1:3]; assign d[1:2] = a[2:3]; assign d[0] = 9; assign d[3:4] = par;
  always_comb c = sel ? a[1:3] : a[0:2];
  always @(posedge clk) q <= a[0:2];
  initial begin
    a = '{100'h1, {4'h2, 96'h0}, 100'h3, {100{1'b1}}}; two[2][1] = {4'h7, 96'h1}; par = '{10, 11}; #1 clk = 1; #1;
    $display("%p %p", b, c); $display("%p %p", d, q); $display("%p %p", some, o);
    sel = 0; a[0:1] = a[2:3]; i = 6; dyn = a[1:2]; #1;
    $display("%p %p %p %p", a, c, dyn, o); $display("%0d %0d", a[0:1] == a[2:3], a[0:1] == a[1:2]);
    $finish;
  end
endmodule
