// %t with real, very large and rounded times, and %f with an integral argument.
`define UNIT 1us
`define PRECISION 1ns
`timescale `UNIT / `PRECISION
module t;
  realtime half = 2.5;
  time huge = 64'd12345678901234567890;
  logic [79:0] wide = 80'd1_000_000_000_000_000_000_000;
  int negative = -3;
  initial begin
    $printtimescale;
    $display("%0t %0t %0t", half, huge, 12);
    $display("%0f %0.1f %0.0f", 60, negative, wide);
    $display("%s", $sformatf("%0.2f", negative));
    $timeformat(-9, 1, "ns", 0);
    $display("%0t %0t %0t", half, huge, 12);
    $display("%s", $sformatf("%0t", half));
    // IEEE 1800-2023 5.8 rounds a time literal to the time precision.
    $display("%0.6f", 1.2345678us);
    $finish;
  end
endmodule
