// An undeclared name inside brackets, a concatenation or an operator at a port is a net as well.
module m(input logic [3:0] a); initial #1 $display("%b", a); endmodule
module n(output logic a); assign a = 1; endmodule
module t; logic [1:0] s = 2'b10; localparam int P = 2; m u({(K), s, L}); m v(~K); m w({4{Q}}); m x({(K & L), P[1:0], M}); n y((K)); n z(Q); assign {L, M} = s; m g[1:0](({R, 2'b01, K})); generate if (1) begin : b n i((D)); initial #3 $display("%b", D); end endgenerate
 function automatic int f(int x); return x; endfunction m c(f(3)); m e(s + later); logic [1:0] later = 1;   initial #1000 $finish;
endmodule
