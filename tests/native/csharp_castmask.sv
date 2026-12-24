// A sized bit and an unbased fill literal have different extension rules.
module masks #(parameter int W=9, parameter type T=logic [W-1:0]);
  localparam T A = T'('1);
  localparam logic [W-1:0] B = W'(('1));
  T x;
  initial begin
    x = 3;
    if (A != {W{1'b1}} || B != {W{1'b1}}) $stop;
    if ((x ^ T'('1)) != ~x) $stop;
    if (T'(1'b1) != 1 || W'(1'b1) != 1 || T'('0) != 0) $stop;
  end
endmodule
module t;
  masks #(5) small_mask();
  masks #(17) middle_mask();
  masks #(63) high_mask();
  initial begin
    #1;
    $display("CAST_MASK_OK");
    $finish;
  end
endmodule
