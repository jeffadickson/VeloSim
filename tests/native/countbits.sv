// VSIM-M10-QUAL-012. Exercise both packed storage representations.
module t(input bit [7:0] data, input bit a, b,
         output bit [31:0] single_count, pair_count, duplicate_count,
         wide_count, unknown_count);
  bit [128:0] extended_data;
  assign extended_data = {1'b1, 120'b0, data};
  assign single_count = $countbits(data, a);
  assign pair_count = $countbits(data, a, b);
  assign duplicate_count = $countbits(data, a, a);
  assign wide_count = $countbits(extended_data, a);
  assign unknown_count = $countbits(data, 1'bx, 1'bz);
endmodule
