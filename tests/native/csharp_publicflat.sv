// VSIM-M10-QUAL-225. Exercise a non-port by flat HDL name.
module t;
  bit [7:0] internal_byte;
  bit [7:0] changed;
  bit enable;
  tri bus;
  assign bus = internal_byte[0];
  assign bus = enable ? 1'b1 : 1'bz;
  integer forced, active, zeros, ones, unknowns;
  bit multiple;
  always_comb multiple = $countdrivers(bus, forced, active, zeros, ones, unknowns);
  wire [79:0] wide;
  assign wide = '1;
  integer wide_flag, wide_count, wide_zeros, wide_ones;
  bit wide_multiple;
  always_comb wide_multiple = $countdrivers(wide[78], wide_flag, wide_count, wide_zeros, wide_ones);
  always_comb changed=internal_byte+1;
endmodule
