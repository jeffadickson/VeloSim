// VSIM-M10-QUAL-194. A rejected intermediate preference must
// not discard an older, compatible one. Disabled fields are state.
class Pref;
  rand int a;
  rand int b;
  constraint hard_a { a inside {[5:15]}; }
  constraint older { soft a inside {[6:9]}; }
  constraint conflict { soft a==14; }
  constraint newer { soft a<12; }
  constraint other { soft b==27; }
endclass
module t;
  initial begin
    automatic Pref p=new;
    repeat (64) begin
      if (!p.randomize()) $stop;
      if (p.a<6 || p.a>9 || p.b!=27) $stop;
    end
    if (!p.randomize() with {a==13;}) $stop;
    if (p.a!=13 || p.b!=27) $stop;
    p.a.rand_mode(0);
    if (!p.randomize() || p.a!=13) $stop;
    p.a=42;
    if (p.randomize() || p.a!=42) $stop;
    $display("SOFT_OK");
    $finish;
  end
endmodule
