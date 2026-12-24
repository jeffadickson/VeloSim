`timescale 1ns/1ps
module top(output logic [2:0] audit_code);
logic condition, left_value, right_value, result;
initial begin condition = 1'bx; left_value = 1'bz; right_value = 1'bz;
 result = condition ? left_value : right_value;
 audit_code = (result === 1'bz); $finish;
end
endmodule
