// Check dimensions independently of the loops, then invoke twice.
// A stale automatic vector or a missing singleton fails on value or size.
module t;
  typedef int numbers[$];
  numbers q[$];
  int visits;
  task automatic compare();
    int refrows[][]='{'{0},'{1},'{2,3},'{4},'{5,6}};
    if (refrows.size()!=5 || refrows[2].size()!=2) $stop;
    for(int i=0;i<q.size();i++) begin
      if (q[i].size()!=refrows[i].size()) $stop;
      for(int j=0;j<q[i].size();j++) begin
        if (q[i][j]!==refrows[i][j]) $stop;
        visits++;
      end
    end
    refrows[0][0]=99;
    refrows[2]='{10};
  endtask
  initial begin
    visits=0;
    q='{{1},numbers'{2,3},numbers'{4}};
    q.push_front('{0});
    q.push_back('{5,6});
    if (q.size()!=5 || q[0].size()!=1 || q[3][0]!=4) $stop;
    compare();
    compare();
    if (visits!=14 || q[0][0]!=0 || q[2][1]!=3) $stop;
    $display("ALIAS_ROWS_OK");
    $finish;
  end
endmodule
