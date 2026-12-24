// Arithmetic-only independent reference for VSIM-M10-QUAL-213.
// No class constraints or randomization semantics are claimed here.
module t;
  integer exponent, k, expected;
  reg [6:0] truncated;
  reg [3:0] narrow;
  initial begin
    for (exponent=-3;exponent<=10;exponent=exponent+1) begin
      truncated=7'(3**exponent);
      expected=exponent<0 ? 0 : 1;
      for (k=0;k<exponent;k=k+1) expected=(expected*3)&127;
      if (truncated!==expected[6:0]) $fatal(1,"bad exponent %d",exponent);
    end
    for (exponent=0;exponent<=7;exponent=exponent+1) begin
      narrow=4'(2**exponent);
      if (narrow!==(4'b1<<exponent)) $fatal(1,"bad shift %d",exponent);
    end
    $display("22 REFERENCE VALUES OK");
  end
endmodule
