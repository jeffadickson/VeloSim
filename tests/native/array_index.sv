// VSIM-M10-QUAL-032. The position is independent of the stored value.
module t;
  int q[$], d[], m[int];
  int s, p;
  initial begin
    q.push_back(9); q.push_back(5); q.push_back(7);
    s=q.sum() with (item.index);
    p=q.sum() with (item * item.index);
    $display("%0d %0d",s,p);
    d=new[3]; d[0]=3; d[1]=6; d[2]=8;
    s=d.sum() with (item.index + item);
    $display("%0d",s);
    m[3]=11; m[8]=4;
    s=m.sum() with (item.index);
    p=m.sum() with (item * item.index);
    $display("%0d %0d",s,p);
    $finish;
  end
endmodule
