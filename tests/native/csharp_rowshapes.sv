// A probe must check concrete counts and values even if a reference
// suite's diagnostic macro only prints mismatches on some backends.
module t;
  int q[3][$];
  int map[int][$];
  int d[2][];
  int jagged[][$]='{'{3},'{4,5}};
  int empty[$][]='{};
  int pairs[$][2]='{'{7,8}};
  int count;
  initial begin
    if (empty.size()!=0 || pairs.size()!=1 || pairs[0][1]!=8) $stop;
    if (jagged.size()!=2 || jagged[0].size()!=1 || jagged[1].size()!=2) $stop;
    if (jagged[0][0]!=3 || jagged[1][1]!=5) $stop;
    if ($sformatf("%p",jagged)!="'{'{'h3}, '{'h4, 'h5}}") $stop;
    if (map.num()!=0 || map[-2].size()!=0 || map.num()!=0) $stop;
    map[-2].push_back(9);
    map[3].push_front(4);
    if (map.num()!=2 || map[-2][0]!=9 || map[3][0]!=4) $stop;
    q[0]='{1,2};
    q[1]='{3};
    q[2]={};
    q[2].push_back(4);
    q[0].push_front(5);
    if (q[0].pop_back()!=2 || q[0].size()!=2 || q[0][0]!=5) $stop;
    if (q[1].size()!=1 || q[1][0]!=3 || q[2][0]!=4) $stop;
    count=0;
    foreach(q[i,j]) count++;
    if (count!=4) $stop;
    d[0]='{7};
    d[1]='{8,9};
    if (d[0].size()!=1 || d[0][0]!=7 || d[1][1]!=9) $stop;
    $display("ROW_SHAPES_OK");
    $finish;
  end
endmodule
