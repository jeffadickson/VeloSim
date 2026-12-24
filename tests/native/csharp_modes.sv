// VSIM-M10-QUAL-192. Named constraint flags are per instance and
// remain separate from rand_mode and from the RNG permutation.
class Item;
  rand bit [7:0] x;
  constraint low { x==12; }
  constraint high { x==31; }
  function new();
    high.constraint_mode(0);
  endfunction
endclass
class Spinner;
  randc bit [1:0] x;
  constraint nonzero { x!=0; }
endclass
module t;
  initial begin
    automatic Item a=new;
    automatic Item b=new;
    automatic Spinner s=new;
    automatic int seen;
    if (!a.low.constraint_mode || a.high.constraint_mode) $stop;
    a.high.constraint_mode(1);
    a.x=91;
    if (a.randomize() || a.x!=91) $stop;
    a.low.constraint_mode(0);
    if (a.low.constraint_mode() || !a.high.constraint_mode()) $stop;
    if (!b.low.constraint_mode || b.high.constraint_mode) $stop;
    if (!a.randomize() || a.x!=31 || !b.randomize() || b.x!=12) $stop;
    a.x.rand_mode(0);
    a.high.constraint_mode(0);
    if (!a.randomize() || a.x!=31) $stop;
    a.low.constraint_mode(1);
    if (a.randomize() || a.x!=31) $stop;
    repeat (16) begin
      seen=0;
      repeat (3) begin
        s.nonzero.constraint_mode(1);
        if (!s.randomize()) $stop;
        seen=seen | (1 << s.x);
      end
      if (seen!=14) $stop;
      if (!s.randomize()) $stop;
      s.nonzero.constraint_mode(0);
      seen=0;
      repeat (4) begin
        if (!s.randomize()) $stop;
        seen=seen | (1 << s.x);
      end
      if (seen!=15) $stop;
      if (!s.randomize()) $stop;
      s.nonzero.constraint_mode(1);
    end
    $display("MODE_OK");
    $finish;
  end
endmodule
