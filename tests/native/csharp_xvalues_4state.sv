// X reaches run-time code through nets, calls and real comparisons in four-state mode.
module t;
  typedef enum logic [1:0] {ZERO, ONE, TWO, THREE, XXX = 2'bxx} num_t;
  logic signed [3:0] value = -4'sd3;
  wire signed [3:0] net = value;
  wire [3:0] quotient = 4'd1 / 4'd0;
  logic [3:0] early = 0;

  // Constant arguments must not turn X into 0.
  function automatic logic member(input num_t n);
    return n inside {ONE, THREE};
  endfunction
  function automatic logic same(input num_t n = XXX);
    return n == ONE;
  endfunction

  // The size comes from the type, although the call itself can't be folded.
  function logic [6:0] kept;
    logic [6:0] last;
    kept = last;
  endfunction

  // Nets have their drivers' values when the first initial block runs.
  initial early = net;

  initial begin
    if (early !== 4'hd) $stop;
    if (quotient !== 4'bxxxx) $stop;
    if (member(ONE) !== 1'b1 || member(TWO) !== 1'b0 || member(XXX) !== 1'bx) $stop;
    if (same(ONE) !== 1'b1 || same() !== 1'bx) $stop;
    if ((4.0 inside {[4'd1:4'd2], [4'd3:4'd5]}) !== 1'b1) $stop;
    if ((2.5 inside {4'd2, [4'd3:4'd5]}) !== 1'b0) $stop;
    if ((2.5 > 4'd2) !== 1'b1 || (2.0 != 4'd2) !== 1'b0) $stop;
    if ($signed(4'hf) !== -1 || $unsigned(value) !== 4'd13) $stop;
    if ($bits(kept()) !== 7 || kept() !== 7'bx) $stop;
    $display("XVALUES_4STATE_OK");
    $finish;
  end
endmodule
