`timescale 1ns/1ps
module top(output logic audit_select);
logic [3:0] a; logic [1:0] index;
initial begin a = 4'b1111; index = 2'bxx;
 audit_select = $isunknown(a[index]); $finish;
end
endmodule
