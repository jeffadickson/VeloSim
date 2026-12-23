// File input overlays existing sparse storage. Address zero is implicit,
// while the gap to the retained element needs an explicit hex address.
module t;
  bit [7:0] src[int];
  bit [7:0] dst[int];
  initial begin
    src[0]=8'h15;
    src[1]=8'hc1;
    src[16]=8'h55;
    dst[0]=8'hac;
    dst[32]=8'h73;
    $writememh("source.mem",src);
    $readmemh("source.mem",dst);
    if (dst.size()!=4 || dst[0]!=8'h15 || dst[1]!=8'hc1) $stop;
    if (dst[16]!=8'h55 || dst[32]!=8'h73) $stop;
    $writememh("overlay.mem",dst);
    $display("SPARSE_OVERLAY_OK");
    $finish;
  end
endmodule
