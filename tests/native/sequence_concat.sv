module t;
  string a[];
  string q[$];
  int d[];
  int b[$];
  initial begin
    a = {a, "one"};
    q = {"two", a, "three"};
    a = {q, a, q[1]};
    $display("%0d %s %s %s %s %s", a.size(), a[0], a[1], a[2], a[3], a[4]);
    b = {2, 3};
    d = {1, b, 4};
    b = {b, d, b};
    $display("%0d %0d %0d %0d %0d %0d %0d %0d %0d", b.size(),
             b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7]);
    $finish;
  end
endmodule
