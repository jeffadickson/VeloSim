// $sformatf and $display show a time with %t in the units of $timeformat, at first the smallest precision (20.4.3).
`timescale 1ns/10ps
module t;
  logic [7:0] n = 7;
  real r = 2.5;
  task show;
    $display("%s", $sformatf("%0t|%t|%8t|%-8t|", n, n, n, n));
    $display("%0t|%t|%8t|%-8t|", n, n, n, n);
    $display("%s", $sformatf("%0t|%t|%0t|", r, r, $time));
    $display("%0t|%t|%0t|", r, r, $time);
  endtask
  initial begin
    #3 show;
    $timeformat(-9, 1, "ns", 8);
    show;
    $timeformat(-12, 0, "ps", 12);
    show;
    $finish;
  end
endmodule
