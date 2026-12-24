// The queue bound and the element width are unrelated to the live extent.
module t;
  int q[$:7];
  bit [3:0] d[];
  bit single[$];
  initial begin
    if ($size(q)!=0 || $right(q)!=-1 || $high(q)!=-1) $stop;
    if ($left(q)!=0 || $low(q)!=0 || $increment(q)!=-1) $stop;
    if ($dimensions(q)!=2 || $unpacked_dimensions(q)!=1 || $dimensions(single)!=1) $stop;
    q.push_back(2);
    q.push_back(5);
    if ($size(q,1)!=2 || $high(q)!=1 || $right(q)!=1) $stop;
    q.delete();
    if ($size(q)!=0 || $right(q)>=0) $stop;
    if ($right(d)>=0 || $size(d)!=0) $stop;
    d=new[5];
    if ($size(d)!=5 || $high(d)!=4 || $right(d)!=4) $stop;
    if ($size(d,2)!=4 || $left(d,2)!=3 || $right(d,2)!=0) $stop;
    $display("LIVE_QUERY_OK");
    $finish;
  end
endmodule
