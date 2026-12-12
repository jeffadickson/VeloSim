`timescale 1ns/1ps
module top(output logic [2:0] audit_code);
logic [1:0] value;
initial begin value = 2'bx1; audit_code = 0;
 case(value) 2'b01: audit_code = 7; default: audit_code = 1; endcase
 casex(value) 2'b01: audit_code = audit_code + 2; default: audit_code = 0; endcase
 $finish;
end
endmodule
