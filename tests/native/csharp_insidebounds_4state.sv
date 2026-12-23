// A reversed range is empty, and an unknown bound or value is unknown.
module t;
  logic [3:0] x, lo;
  function automatic logic reversed(input logic [3:0] v);
    return v inside {[4'd5:4'd3]};
  endfunction
  initial begin
    for (int i = 0; i < 16; ++i) begin
      x = i;
      if (reversed(x) !== 1'b0) $stop;
      if ((x inside {[4'd3:4'd5]}) !== (i >= 3 && i <= 5)) $stop;
    end
    x = 4'b0100;
    lo = 4'b00x0;
    if ((x inside {[lo:4'd5]}) !== 1'bx) $stop;
    if ((x inside {4'd4, [lo:4'd5]}) !== 1'b1) $stop;
    $display("INSIDEBOUNDS_4STATE_OK");
    $finish;
  end
endmodule
