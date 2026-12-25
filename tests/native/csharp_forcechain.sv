// A force may follow a net, also one that another force drives (IEEE 1800-2017 10.6.2).
module add(input [3:0] i, output [3:0] o); assign o = i + 1; endmodule
module t;
  reg [3:0] a, v, n;
  wire [3:0] b, d, e;
  wire [99:0] w = {25{a}};
  reg [99:0] wide;
  assign b = 1;
  assign e = v ^ 4'h8;
  add s(.i(b), .o(d));
  initial begin
    a = 0; n = 0;
    #1 force b = a; force v = d; force n[1:0] = d[1:0]; force wide = w;
    #1 $display("%h %h %h %h %h %h", b, d, v, e, n, wide);
    a = 5;
    #1 $display("%h %h %h %h %h %h", b, d, v, e, n, wide);
    release b;
    #1 $display("%h %h %h %h %h", b, d, v, e, n);
    release v; release n[1:0]; release wide; force b = 7;
    #1 $display("%h %h %h %h %h", b, d, v, e, n);
    v = 0;
    #1 $display("%h %h", v, e);
    $finish;
  end
endmodule
