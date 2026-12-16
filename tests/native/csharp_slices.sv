// Queue ranges are inclusive and clipped. Read a snapshot before
// replacing the destination, including aliased concatenations.
module t;
  int q[$], src[$:3], r[$], index[$], calls;
  typedef string names_t[$];
  names_t names;
  function automatic int low();
    calls++;
    return 1;
  endfunction
  initial begin
    src='{1,2,3,4};
    q=src[low():$-1];
    if (calls!=1 || q.size()!=2 || q[0]!=2 || q[$]!=3) $stop;
    q=src[-3:1];
    if (q.size()!=2 || q[0]!=1 || q[1]!=2) $stop;
    q=src[2:9];
    if (q.size()!=2 || q[0]!=3 || q[1]!=4) $stop;
    q=src[3:1];
    if (q.size()!=0) $stop;
    q=src[8:$];
    if (q.size()!=0) $stop;
    q=q[0:$];
    if (q.size()!=0) $stop;
    q=src[0:$];
    q[$-1]=7;
    index='{0,1};
    if (q[index[$]]!=2 || q[2]!=7 || src[2]!=3) $stop;
    q={q[$],q[0:$-1]};
    if (q.size()!=4 || q[0]!=4 || q[1]!=1 || q[2]!=2 || q[3]!=7) $stop;
    r=q[$-2:$];
    q[0]=100;
    if (r.size()!=3 || r[0]!=1 || r[1]!=2 || r[2]!=7) $stop;
    q[1:3]='{21,22,23};
    if (q.size()!=4 || q[0]!=100 || q[1]!=21 || q[2]!=22 || q[3]!=23) $stop;
    q[1:3]=q[0:2];
    if (q[1]!=100 || q[2]!=21 || q[3]!=22) $stop;
    q[0:0]='{77};
    if (q[0]!=77 || q[1]!=100 || q.size()!=4) $stop;
    names='{"a"};
    names[0:0]='{"b"};
    names={names,"c","d"};
    if ($sformatf("%p",names[1:$])!="'{\"c\", \"d\"}") $stop;
    names={names[0],names[2:$]};
    if (names.size()!=2 || names[0]!="b" || names[1]!="d") $stop;
    repeat (2) begin
      static string pool[$]='{"red","blue"};
      names=pool;
      if (names.size()!=3-calls) $stop;
      if (calls==1 && names[0]!="red") $stop;
      if (calls==2 && names[0]!="blue") $stop;
      pool.delete(0);
      calls++;
    end
    $display("QUEUE_SLICES_OK");
    $finish;
  end
endmodule
