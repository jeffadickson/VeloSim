// VSIM-M10-QUAL-225. Exercise a non-port by flat HDL name.
module t;
  bit [7:0] internal_byte;
  bit [7:0] changed;
  always_comb changed=internal_byte+1;
endmodule
