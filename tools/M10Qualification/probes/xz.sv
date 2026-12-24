`timescale 1ns/1ps
module top;
logic [3:0] a; logic [3:0] b;
initial begin a = 4'b1xz0; b = 4'b1xz0;
 $display("eq=%0d neq=%0d unk=%0d", a === b, a !== 4'b1000, $isunknown(a)); $finish;
end
endmodule
