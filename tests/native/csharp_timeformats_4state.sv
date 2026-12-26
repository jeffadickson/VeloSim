// %t converts from the time unit of the scope in four-state models too, and shows an unknown value as x.
`timescale 1ns/10ps
module t(input clk);
  reg [7:0] n = 7, x;
  reg [1:0] step = 0;
  string s;
  always @(posedge clk) begin
    step <= step + 1;
    $sformat(s, "%0t|%t|%8t|%-8t|%0t", n, n, n, n, x);
    $display("%s", s);
    $display("%0t|%t|%8t|%-8t|%0t|%4t|%-4t|", n, n, n, n, x, x, x);
    $timeformat(-9, 1, "ns", 8);
    if (step == 1) $finish;
  end
endmodule
