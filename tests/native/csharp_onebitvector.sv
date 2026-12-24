// One-bit vectors whose only index is not zero, and the width of $stime.
module s_m1(input i, output logic o); assign o = ~i; endmodule
module l_m1(input [1:0] di, output logic [1:0] do_); assign do_ = di; endmodule
module t_m1; logic [1:1] a, b, c; logic [1:1][3:0] m; logic [2:0] q; logic z=0; logic [1:0] o; wire [1:1] w;
 s_m1 u(.i(z), .o(a[1])); s_m1 u2(z, w[1]); l_m1 v(.di({a[1], w[1]}), .do_({o[1],o[0]})); assign b[1]=~z; always_comb c[1]=1; assign m[1]=5; assign q[1]=a[1]; assign q[2]=w[1]; assign q[0]=0;
 initial begin #1 $display("%b %b %b %h %b %b %b", a, b, c, m, q, o, w); $display("t_m1 ", $stime, $time); $display("%d|%d|%0d", $stime, $time, $stime); end endmodule
module t_m2; logic [1:1] c; logic [3:3] d; logic [0:0] e; logic x;
 initial begin c[1]=1; d[3]=1; e[0]=1; x=c[1]; #3 $display("%b %b %b %b %b", c, d, e, x, d[3]);  end endmodule
module t; t_m1 i_m1(); t_m2 i_m2();
  initial #100 begin $display("ONEBITVECTOR_OK"); $finish; end
endmodule
