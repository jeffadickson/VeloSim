// VSIM-M10-QUAL-225. Exercise a non-port by flat HDL name.
module t(input bit clk);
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
  wire [2:5] ascending;
  assign ascending = 4'b1010;
  bit [3:0] live;
  integer bit_flag, bit_count;
  bit bit_multiple;
  always_comb bit_multiple = $countdrivers(ascending[3], bit_flag, bit_count);
  wire [4:4] single_bit;
  assign single_bit = 1'b0;
  bit sv_force, source;
  always @(posedge clk) begin
    if (sv_force) begin
      force bus = source;
      force single_bit = source;
      force ascending = live;
    end else begin
      release bus;
      release single_bit;
      release ascending;
    end
  end
endmodule
