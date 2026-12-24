// Sweep all low bytes twice in distinct 65-bit key domains.
module t;
  int m[bit [64:0]];
  bit [64:0] a, b;
  int i, bad;
  initial begin
    bad=0;
    for (i=0;i<256;i++) begin
      a=i;
      b=65'h1_00000000_00000000 + i;
      m[a]=i+1;
      m[b]=i+257;
    end
    $display("size=%0d",m.size());
    for (i=255;i>=0;i--) begin
      a=i;
      b=65'h1_00000000_00000000 + i;
      if (m[a] != i+1 || m[b] != i+257) bad++;
      m.delete(a);
      if (m.exists(a) || !m.exists(b)) bad++;
    end
    $display("left=%0d bad=%0d",m.size(),bad);
    $finish;
  end
endmodule
