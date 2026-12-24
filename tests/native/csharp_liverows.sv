// Row literals follow declaration order, including nonzero bounds.
module t;
  byte dyn[][3:1];
  int ascending[][5:7];
  int seen;
  initial begin
    int qq[$][$];
    dyn = new[2];
    dyn[0]='{11,12,13};
    dyn[1]='{21,22,23};
    if (dyn[0][1]!=13 || dyn[0][3]!=11 || dyn[1][2]!=22) $stop;
    dyn[0][2]=66;
    if (dyn[0][2]!=66 || dyn[1][2]!=22) $stop;
    ascending=new[1];
    ascending[0]='{31,32,33};
    if (ascending[0][5]!=31 || ascending[0][7]!=33) $stop;
    seen=0;
    foreach(dyn[i,j]) begin
      if (j!=3-(seen%3) || i!=seen/3) $stop;
      seen++;
    end
    if (seen!=6) $stop;
    qq[0][0]=5;
    qq[1][0]=7;
    qq[0][1]=11;
    if (qq.size()!=2 || qq[0].size()!=2 || qq[1].size()!=1) $stop;
    if (qq[1][0]!=7 || qq[0][1]!=11 || qq[0][0]!=5) $stop;
    $display("SEQUENCE_ROWS_OK");
    $finish;
  end
endmodule
