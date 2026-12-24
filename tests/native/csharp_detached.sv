// VSIM-M10-QUAL-211. Weights are evaluated when children start,
// after the parent changes the selector and then suspends.
module t;
  int count, weight, wrong;
  initial begin
    weight=0;
    for (int i=0; i<64; ++i) begin
      fork
        randcase
          weight: count++;
          1-weight: wrong++;
        endcase
      join_none
    end
    if (count!=0 || wrong!=0) $stop;
    weight=1;
    #1;
    if (count!=64 || wrong!=0) $stop;
    $display("DEFERRED_OK");
    $finish;
  end
endmodule
