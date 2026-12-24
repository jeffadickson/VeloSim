// VSIM-M10-QUAL-229. Derive expected values from individual calls
// and verify the next draw even when most high bits are discarded.
module t;
  process p;
  int unsigned a, b, c, d;
  bit [6:0] narrow;
  bit [63:0] pair;
  bit [74:0] wide;
  bit [4:0] picks;
  initial begin
    p=process::self();
    for (int seed=1; seed<=256; ++seed) begin
      p.srandom(seed);
      a=$random;
      b=$random;
      c=$random;
      d=$random;
      p.srandom(seed);
      narrow={$random,$random,$random};
      if (narrow!=a[6:0] || $random!=d) $stop;
      p.srandom(seed);
      pair={$random,$random};
      if (pair!={b,a} || $random!=c) $stop;
      p.srandom(seed);
      wide={$random,$random,$random};
      if (wide[74:64]!=c[10:0] || wide[63:0]!={b,a} || $random!=d) $stop;
      p.srandom(seed);
      picks={{$random}[17],{$random}[17],{$random}[17]};
      if (picks!={2'b0,c[17],b[17],a[17]} || $random!=d) $stop;
    end
    $display("STREAM_OK");
    $finish;
  end
endmodule
