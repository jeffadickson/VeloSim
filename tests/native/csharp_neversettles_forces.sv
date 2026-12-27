// Forces that follow each other without end
module t;
  logic [7:0] a, b, next_a, next_b;
  assign next_a = a + 1;
  assign next_b = b + 1;
  initial begin
    #3 $display("BEFORE");
    force a = next_b;
    force b = next_a;
    #3 $display("UNREACHABLE");
    $finish;
  end
endmodule
