// An explicit variable list replaces the active set for just one solve.
class Sample;
  rand int a;
  int b;
  function void exercise();
    int ok;
    a=88;
    b=77;
    ok=randomize(b) with { b>2 && b<4; };
    if (ok!=1 || b!=3 || a!=88) $stop;
    ok=randomize(b) with { b>2 && b<3; };
    if (ok!=0 || b!=3 || a!=88) $stop;
    a.rand_mode(0);
    ok=randomize(a) with { a>9 && a<11; };
    if (ok!=1 || a!=10 || b!=3 || a.rand_mode()!=0) $stop;
    a.rand_mode(1);
    ok=this.randomize() with { a>11 && a<13; };
    if (ok!=1 || a!=12 || b!=3) $stop;
  endfunction
endclass
module t;
  Sample s;
  int ok;
  initial begin
    s=new;
    repeat (32) s.exercise();
    ok=s.randomize(b) with { b>40 && b<42; };
    if (ok!=1 || s.b!=41 || s.a!=12) $stop;
    $display("explicit field checked");
    $finish;
  end
endmodule
