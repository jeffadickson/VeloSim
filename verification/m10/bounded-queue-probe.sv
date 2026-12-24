// The bound is the maximum legal index. Appending to a full
// queue drops the new item. Front insertion evicts the old tail.
module t;
  localparam int LAST = 1;
  int q[$:LAST];
  int one[$:0];
  int calls;
  function int next_item();
    calls++;
    return 99;
  endfunction
  initial begin
    q.push_back(2);
    q.push_back(4);
    q.push_back(next_item());
    if (calls!=1 || q.size()!=2 || q[0]!=2 || q[1]!=4) $stop;
    q.push_front(5);
    if (q.size()!=2 || q[0]!=5 || q[1]!=2) $stop;
    q[2]=next_item();
    if (calls!=2 || q.size()!=2 || q[0]!=5 || q[1]!=2) $stop;
    q.delete();
    q[0]=12;
    if (q.size()!=1 || q[0]!=12) $stop;
    one.push_front(7);
    one.push_front(9);
    if (one.size()!=1 || one[0]!=9) $stop;
    $display("BOUNDED_BEHAVIOR_OK");
    $finish;
  end
endmodule
