`timescale 1ns/1ps
module top;
logic [3:0] narrow; int signed s; logic [7:0] u;
initial begin narrow = 8'hf3; s = -1; u = 8'hff;
 $display("trunc=%0d mixed=%0d shift=%0d signed=%0d", narrow, s < u, 32'h80000000 >> 31, 8'sh80 >>> 2); $finish;
end
endmodule
