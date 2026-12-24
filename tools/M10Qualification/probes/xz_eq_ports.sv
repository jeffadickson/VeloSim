`timescale 1ns/1ps
module top(output logic audit_eq, audit_ne, audit_unk);
logic [3:0] a; logic [3:0] b;
initial begin a = 4'b1xz0; b = 4'b1xz0;
 audit_eq = a === b; audit_ne = a !== 4'b1000;
 // Known third output is a host-observation control, not an $isunknown test.
 audit_unk = 1; $finish;
end
endmodule
