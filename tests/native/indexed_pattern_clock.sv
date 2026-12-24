// VSIM-M10-QUAL-041. Rotate a descending array with explicit indices
// and form an ascending packed result from the same old values.
module t(input bit clk, input int x, input int y, input int z,
         output int first, output int middle, output int last,
         output logic [0:2][7:0] packed_result);
  int a[4:2];
  always @(posedge clk) begin
    a = '{3:y, 2:z, 4:x};
    a = '{2:a[4], 4:a[3], 3:a[2]};
    first = a[4];
    middle = a[3];
    last = a[2];
    packed_result = '{1:a[3], 0:a[4], 2:a[2]};
  end
endmodule
