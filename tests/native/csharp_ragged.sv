// Preserve live ragged row lengths when the outer queue grows.
class Rows;
  rand int q[$][$];
  constraint count { q.size() == 3; }
  function new();
    q = '{ '{3,4}, '{8} };
  endfunction
  function void check();
    if (q.size()!=3 || q[0].size()!=2 || q[1].size()!=1 || q[2].size()!=0) $stop;
    if (q[0][0]==3 && q[0][1]==4) $stop;
  endfunction
endclass
module t;
  initial begin
    automatic Rows r=new;
    r.srandom(345002);
    if (!r.randomize()) $stop;
    r.check();
    $display("ROWS_OK");
    $finish;
  end
endmodule
