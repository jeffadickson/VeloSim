module t(input logic [7:0] base,
         input logic [7:0] exponent,
         input logic upper,
         output logic [63:0] lo, hi,
         output logic [7:0] narrow,
         output logic signed [7:0] reciprocal,
         output logic [63:0] parity,
         output logic [7:0] shifted, arith, selected,
         output logic [7:0] signed_power_bits);
  wire [127:0] result = base ** exponent;
  assign lo = result[63:0];
  assign hi = result[127:64];
  assign narrow = base ** exponent;
  assign reciprocal = $signed(base) ** $signed(exponent);
  wire [64:0] count = {upper, 56'd0, exponent};
  assign parity = base ** count;
  assign shifted = base << count;
  assign arith = $signed(base) >>> count;
  assign selected = {8'h12, 8'h34}[base[2:0]+:8];
  assign signed_power_bits = $signed(base) ** $signed(exponent);
endmodule
