// A cycle has no valid solve order.
class LoopOrder;
  rand bit a,b;
  constraint order_c {
    solve a before b;
    solve b before a;
  }
endclass
module t;
  LoopOrder c;
  initial begin
    c=new;
    if (!c.randomize()) $stop;
    $finish;
  end
endmodule
