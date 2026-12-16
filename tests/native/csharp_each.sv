// VSIM-M10-QUAL-193. Ensure empty cases, failure atomicity,
// width and length, with actively visited elements in both containers.
module t;
  bit [7:0] q[$];
  bit [31:0] a[];
  initial begin
    automatic int visits=0;
    if (!std::randomize(q) with { foreach(q[j]) q[j]>8'd255; }) $stop;
    if (q.size()!=0) $stop;
    q={8'd1,8'd2,8'd3};
    if (std::randomize(q) with { foreach(q[j]) q[j]>8'd9 && q[j]<8'd8; }) $stop;
    if (q.size()!=3 || q[0]!=1 || q[1]!=2 || q[2]!=3) $stop;
    a=new[4];
    repeat (32) begin
      if (!std::randomize(q) with { foreach(q[j]) q[j]>8'hFB && q[j]<8'hFD; }) $stop;
      if (!std::randomize(a) with { foreach(a[k]) a[k]>=32'hFFFF_FFFE; }) $stop;
      if (q.size()!=3 || a.size()!=4) $stop;
      foreach (q[i]) begin
        if (q[i]!=252) $stop;
        visits++;
      end
      foreach (a[i]) begin
        if (a[i]<32'hFFFF_FFFE) $stop;
        visits++;
      end
    end
    if (visits!=224) $stop;
    $display("EACH_OK");
    $finish;
  end
endmodule
