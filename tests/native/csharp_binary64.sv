// VSIM-M10-QUAL-240. Exercise both the numeric value and its full
// binary64 representation so a collapsed threshold cannot hide a bad draw.
class Sample;
  rand real value;
endclass
module t;
  Sample s;
  real limit;
  int n, negative;
  bit [63:0] bits, first, ones, zeros;
  initial begin
    s=new;
    limit=1_0.5e-1;
    if ($realtobits(limit)!=64'h3ff0cccccccccccd || 1000 * 0.4 != 400) $stop;
    s.srandom(406003);
    // The raw engine first reaches exponent 2047 on draw 6482 for
    // this seed. Exercise the rejection path before checking replay.
    for (n=0;n<8192;n++) begin
      if (!s.randomize()) $stop;
      bits=$realtobits(s.value);
      if (bits[62:52]==11'h7ff) $stop;
      if (n==0) first=bits;
      if (s.value < 0) negative++;
      if ((s.value < 0) != (bits[63] && bits[62:0]!=0)) $stop;
      ones=ones | bits;
      zeros=zeros | ~bits;
    end
    if (negative<3200 || negative>4992 || ones!='1 || zeros!='1) $stop;
    s.srandom(406003);
    if (!s.randomize() || $realtobits(s.value)!=first) $stop;
    $display("BINARY64_OK");
    $finish;
  end
endmodule
