// VSIM-M10-QUAL-213. A repeated product is independent of the
// exponentiation helper. Check every exponent with an explicit freeze.
class Positive;
  rand int index;
  rand bit [6:0] product;
  constraint link {index inside {[-3:10]}; product==7'(3**index);}
endclass
class Narrow;
  rand bit [3:0] n;
  rand bit [3:0] value;
  constraint link {value==4'(2**n); n inside {[0:7]};}
endclass
module t;
  Positive p;
  Narrow q;
  int expected;
  int seen;
  initial begin
    p=new;
    p.index.rand_mode(0);
    for (int i=-3;i<=10;i++) begin
      p.index=i;
      expected=i<0 ? 0 : 1;
      for (int k=0;k<i;k++) expected=(expected*3)&127;
      if (!p.randomize() || p.product!=expected || p.index!=i) $stop;
    end
    p.index=11;
    p.product=21;
    if (p.randomize() || p.product!=21) $stop;
    q=new;
    q.srandom(314001);
    q.value=0;
    q.value.rand_mode(0);
    repeat (128) begin
      if (!q.randomize() || q.n<4 || q.n>7 || q.value!=0) $stop;
      seen=seen|(1<<q.n);
    end
    if (seen!=240) $stop;
    q.value=3;
    q.n=5;
    if (q.randomize() || q.n!=5 || q.value!=3) $stop;
    q.value=4;
    if (!q.randomize() || q.n!=2) $stop;
    $display("POWER_OK");
    $finish;
  end
endmodule
