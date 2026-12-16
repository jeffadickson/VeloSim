// Queue shrink is a compatibility convention. A deleted element's
// successor moves into the current index, even through a call or continue.
module t;
  int q[$];
  int map[int];
  function automatic void drop(input int pos);
    q.delete(pos);
  endfunction
  initial begin
    int n;
    int seen;
    q = '{2, 2, 3, 4, 4};
    foreach (q[i]) begin
      n++;
      if (n>5) $stop;
      if (q[i]==2) begin
        drop(i);
        continue;
      end
      seen=seen*10+q[i];
      if (q[i]==4) q.delete(i);
    end
    if (n!=5 || seen!=344 || q.size()!=1 || q[0]!=3) $stop;
    n=0;
    foreach (q[i]) begin
      n++;
      if (n>2) $stop;
      if (i==0) q.push_back(6);
    end
    if (n!=2 || q[1]!=6) $stop;
    map = '{-4:2, 5:2, 37:3};
    n=0;
    foreach (map[i]) begin
      n++;
      if (n>3) $stop;
      if (map[i]==2) map.delete(i);
    end
    if (n!=3 || map.size()!=1 || !map.exists(37)) $stop;
    $display("SHRINK_OK");
    $finish;
  end
endmodule
