// VSIM-M10-QUAL-029. Cursor scope must not alter the outer integer.
module t;
  int m[string];
  int i;
  int count;
  initial begin
    i=42;
    count=0;
    foreach(m[i]) count++;
    $display("empty=%0d",count);
    m["c"]=4; m["a"]=2; m["b"]=3;
    foreach(m[i]) begin
      if (i=="b") continue;
      $display("%s %0d",i,m[i]);
    end
    foreach(m[i]) begin
      $display("first=%s", i);
      break;
    end
    $display("outer=%0d",i);
    $finish;
  end
endmodule
