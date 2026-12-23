// VSIM-M10-QUAL-175. Unsigned state, captured int bounds and divisors.
// A failed solve must preserve both targets, including sibling fields.
class ParentBound;
  int unsigned inherited;
  function new(); inherited=9; endfunction
endclass
class Divide extends ParentBound;
  rand int unsigned divisor;
  rand int unsigned other;
  int n;
  constraint guard { other < n; }
  function int bounded();
    return this.randomize() with { divisor<=inherited; };
  endfunction
endclass
class Select;
  static function int choose(Divide p,int cap);
    return p.randomize() with { divisor<=cap; divisor>1; n%divisor==0; };
  endfunction
endclass
module t;
  initial begin
    typedef Divide divider_t;
    automatic divider_t p=new;
    automatic int ok;
    p.n=49;
    ok=Select::choose(p,7);
    if (!ok || p.divisor!=7 || p.other>=49) $stop;
    p.other=23;
    ok=Select::choose(p,6);
    if (ok || p.divisor!=7 || p.other!=23) $stop;
    p.n=0;
    ok=p.randomize();
    if (ok || p.divisor!=7 || p.other!=23) $stop;
    p.n=-1;
    ok=p.randomize() with { divisor>2147483647; };
    if (!ok || p.divisor<=32'h7fffffff || p.other==32'hffffffff) $stop;
    p.n=30;
    p.divisor=4;
    p.divisor.rand_mode(0);
    ok=Select::choose(p,5);
    if (ok || p.divisor!=4) $stop;
    p.divisor.rand_mode(1);
    repeat (128) begin
      ok=p.bounded();
      if (!ok || p.divisor>9 || p.other>=30) $stop;
      ok=Select::choose(p,5);
      if (!ok || p.divisor<=1 || p.divisor>5 || 30%p.divisor!=0) $stop;
    end
    $display("UNSIGNED_OK");
    $finish;
  end
endmodule
