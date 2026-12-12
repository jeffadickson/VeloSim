`timescale 1ns/1ps
module top;
logic signed [7:0] a; logic signed [105:0] w; logic [105:0] q;
initial begin a = -8; w = -106'sd32; q = 106'd1 << 100;
  $display("a=%0d w=%0d q=%0d", a >>> 2, w >>> 2, q[100]); $finish;
end
endmodule
