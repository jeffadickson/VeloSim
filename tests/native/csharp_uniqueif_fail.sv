module t;
  int x = 1;
  int y = 1;
  initial begin
    $display("BEFORE_FAIL");
    unique if (x == 1) $display("ARM_A");
    else if (y == 1) $display("ARM_B");
    $display("UNREACHABLE");
    $finish;
  end
endmodule
