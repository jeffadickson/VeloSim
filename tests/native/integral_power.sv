module t(input logic [7:0] base,
         input logic [7:0] exponent,
         input logic upper,
         output logic [63:0] lo, hi,
         output logic [7:0] narrow,
         output logic signed [7:0] reciprocal,
         output logic [63:0] parity);
  wire [127:0] result = base ** exponent;
  assign lo = result[63:0];
  assign hi = result[127:64];
  assign narrow = base ** exponent;
  assign reciprocal = $signed(base) ** $signed(exponent);
  assign parity = base ** {upper, 56'd0, exponent};
endmodule
