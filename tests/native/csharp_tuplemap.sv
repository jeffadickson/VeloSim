// Distinguish tuple boundaries, shadows and selected-row bounds.
// Check actual totals even when both foreach spellings could be wrong.
module t;
  string x, y, z;
  int m[string][string][string];
  int q[3][$];
  int d[][];
  int a[$][3];
  int n, sum;
  initial begin
    x="X"; y="Y"; z="Z";
    m["a"]["bc"][""]=3;
    m["ab"]["c"][""]=4;
    m["a"]["b"]["c"]=2;
    m[""]["abc"][""]=1;
    n=0;
    foreach (m[x,y,z]) begin
      n++;
      if (m[x][y][z]!=n) $stop;
      m[x][y][z]+=10;
    end
    if (n!=4 || m["a"]["bc"][""]!=13 || m["a"]["b"]["c"]!=12) $stop;
    if (x!="X" || y!="Y" || z!="Z") $stop;
    q[0]='{1,2};
    q[2]='{3};
    d='{'{4},'{5,6}};
    a='{'{7,8,9},'{10,11,12}};
    n=0; sum=0;
    foreach (q[i]) foreach (q[i][j]) begin n++; sum+=q[i][j]; end
    if (n!=3 || sum!=6) $stop;
    foreach (d[i]) foreach (d[i][j]) begin n++; sum+=d[i][j]; end
    if (n!=6 || sum!=21) $stop;
    foreach (a[i]) foreach (a[i][j]) begin n++; sum+=a[i][j]; end
    if (n!=12 || sum!=78) $stop;
    $display("TUPLE_MAP_OK");
    $finish;
  end
endmodule
