module t;
  bit [7:0] internal_byte;
  // No SV force, public marker or $countdrivers on these nets.
  wire [10:3] plain;
  assign plain = internal_byte;
  wire [7:0] inverted = ~plain;
  wire [1:4] fixed_value = 4'b1101;
  wire plain_scalar = internal_byte[0];
  wire [95:0] plain_wide = {12{internal_byte}};
endmodule
