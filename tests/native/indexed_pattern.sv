// Key order differs from declared order. The second assignment reads
// both old elements and must not observe any partially written result.
module t;
  typedef logic [0:2][7:0] word_t;
  word_t p;
  int d[3:2];
  int a[-1:1];
  function automatic word_t make(input int x, input int y, input int z);
    make = '{2:z, 0:x, 1:y};
  endfunction
  initial begin
    p = make(257, 2, 3);
    $display("%0h", p);
    d = '{2:20, 3:30};
    $display("%0d %0d", d[2], d[3]);
    d = '{2:d[3], 3:d[2]};
    $display("%0d %0d", d[2], d[3]);
    a = '{1:3, -1:1, default:2};
    $display("%0d %0d %0d", a[-1], a[0], a[1]);
    $finish;
  end
endmodule
