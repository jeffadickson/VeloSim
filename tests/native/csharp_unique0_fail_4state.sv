// unique0 allows no match but must report more than one.
module t;
  logic a = 1, b = 1;
  int hits = 0;
  initial begin
    unique0 case (2'd3)
      2'd0: hits = 100;
      2'd1: hits = 200;
    endcase
    if (hits != 0) $stop;
    $display("BEFORE_FAIL %m");
    unique0 case (1'b1)
      a: hits = 1;
      b: hits = 2;
    endcase
    $display("UNREACHABLE");
    $finish;
  end
endmodule
