// Reject simultaneous shape-changing and same-shape row constraints.
class Mixed;
  rand int a[$][];
  constraint dimension { a.size() == 3; }
  constraint row { foreach(a[i,j]) a[i][j] == i+j; }
endclass
module t;
  Mixed m;
  initial begin
    m=new();
    if (!m.randomize()) $stop;
    $finish;
  end
endmodule
