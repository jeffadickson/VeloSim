// The invalid columns would be valid addresses after naive flattening.
module t;
  logic [7:0] a[2][3];
  logic [7:0] b[-1:0][-2:0];
  int idx;
  initial begin
    a[1][0] = 55;
    a[0][2] = 66;
    $display("%0h %0h", a[0][3], a[1][-1]);
    a[0][3] = 1;
    a[1][-1] = 2;
    $display("%0d %0d", a[1][0], a[0][2]);
    idx = 3;
    a[0][idx] = 9;
    $display("%0d %0h", a[1][0], a[0][idx]);
    idx = -2;
    b[0][idx] = 77;
    b[-1][1] = 42;
    $display("%0d %0h", b[0][-2], b[-1][1]);
    $finish;
  end
endmodule
