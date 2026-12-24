module t(input logic signed [63:0] a, b,
         output logic signed [63:0] q, r,
         input logic signed [7:0] x, y,
         output logic signed [7:0] q8, r8);
  assign q = a / b;
  assign r = a % b;
  assign q8 = x / y;
  assign r8 = x % y;
endmodule
