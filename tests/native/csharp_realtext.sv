// Real numbers with more than 511 characters keep all of them, a width may have any number of digits, and $rtoi of a
// number that doesn't fit an integer gives its low 32 bits on every processor.
module t;
  real big = 1.0e300, more = -5.0e9;
  string s;
  int n;
  initial begin
    s = $sformatf("%0.300f|", big);
    n = s.len();
    $write("%0d %s ", n, s.substr(n - 4, n - 1));
    s = $sformatf("%700.2f|", 1.5);
    $write("%0d %s ", s.len(), s.substr(695, 700));
    s = $sformatf("%.99999999999999999999d|%s", 5, "end");
    $write("%0d ", s.len());
    $display("%0d %0d %0d %0d %0d", $rtoi(more), $rtoi(-more), $rtoi(big), $rtoi(-3.9), $rtoi(2147483647.5));
    $finish;
  end
endmodule
