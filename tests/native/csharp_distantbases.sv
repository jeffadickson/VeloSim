// Members, arrays and constants of a base class two levels up, through a specialization with a name of its own.
module t;
  typedef logic signed [8:0] v0_t;
  class A; int m = 5; localparam int LA = 7; int hid [2] = '{8, 9}; endclass
  class B #(int N = 3, int M = N * 2) extends A;
    localparam int LB = M + 1; localparam string S = "text"; localparam logic [99:0] W = 100'h123456789abcdef0123;
    v0_t [1:0] f57 [3] = '{default: 18'h2abcd}; int hid = 77; int two [2][3] = '{'{1, 2, 3}, '{4, 5, 6}};
  endclass
  typedef B #(37) b_t;
  class C extends b_t;
    logic [N-1:0] sized = '1;
    function void show(int a);
      $display("%h %h %b %h", f57[a], f57[a][a], ^f57[a][0], f57[a][1][3:0]);
      $display("%0d %0d %0d %0d %s %h %0d", N, M, LA, LB, S, W, M);
      $display("%0d %0d %0d %0d", hid, two[a][2], $bits(sized), $size(two, 2));
      f57[a][1] = 9'h155; foreach (two[i, j]) two[i][j] += N; $display("%h %p", f57[a], two);
    endfunction
  endclass
  class D extends C; function int more(); return LB + M + two[1][1] + super.m; endfunction endclass
  D d = new;
  initial begin d.show(1); $display("%0d", d.more()); $finish; end
endmodule
