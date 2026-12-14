class C;
  int x;
endclass
module t;
  C obj = new;
  C handles[$] = {obj};
  int q[$] = {1,2};
  int d[] = {q};
  string words[$] = {"one","two"};
  initial begin
    obj.x = 45;
    if (handles.size()!=1 || handles[0].x!=45) $stop;
    if (d.size()!=2 || d[1]!=2 || words.size()!=2 || words[1]!="two") $stop;
    $display("init %0d %s %0d",handles[0].x,words[1],d[1]);
    $finish;
  end
endmodule
