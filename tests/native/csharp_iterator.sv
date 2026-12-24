// VSIM-M10-QUAL-182. Recompute projected folds with a procedural
// reference. Also reject a contradictory index-only bound.
class Projected;
  rand int data[6];
  constraint c {
    foreach (data[i]) data[i] inside {[0:i*2]};
    data.sum() with (item.index) == 15;
    data.sum() with ((item.index % 2 == 0) ? item : -item) >= -4;
    data.sum() with (item * item.index) <= 70;
    data.sum() with ((item.index < 3) ? item : 0) <= data.sum() with ((item.index >= 3) ? item : 0);
  }
endclass
class Impossible;
  rand int data[5];
  constraint reject { data.sum() with (item.index * 2) == 19; }
endclass
class Masked;
  rand bit [7:0] data[4];
  constraint check_mask {
    data.and() with (item & 8'hF0) == 8'h50;
    data.sum() with (int'((item & 8'h08) != 0)) >= 2;
  }
endclass
// VSIM-M10-QUAL-182. A static method has no receiver. Its default
// local variables still belong to a single invocation.
class Activation;
  static function void check();
    int seen[byte];
    int scalar=5;
    static int persistent=0;
    if (seen.size()!=0 || scalar!=5) $stop;
    seen[3]=1;
    scalar++;
    persistent++;
    if (seen[3]!=1 || scalar!=6) $stop;
  endfunction
  function void count(input int expected);
    static int calls;
    int count_map[int];
    int count=0;
    calls++;
    if (calls!=expected || count!=0 || count_map.size()!=0) $stop;
    count_map[-1]=1;
    count++;
  endfunction
endclass
module t;
  initial begin
    automatic Activation a=new;
    automatic Projected p=new;
    automatic Impossible bad=new;
    automatic Masked m=new;
    automatic int alt;
    automatic int weight;
    automatic int halves;
    automatic int count;
    automatic bit [7:0] mask;
    a.count(1);
    a.count(2);
    Activation::check();
    Activation::check();
    bad.data[2]=39;
    if (bad.randomize() || bad.data[2]!=39) $stop;
    repeat (64) begin
      if (!p.randomize() || !m.randomize()) $stop;
      alt=0;
      weight=0;
      halves=0;
      for (int i=0;i<6;i++) begin
        if (p.data[i]<0 || p.data[i]>2*i) $stop;
        if (i%2==0) alt+=p.data[i]; else alt-=p.data[i];
        weight+=i*p.data[i];
        if (i<3) halves+=p.data[i]; else halves-=p.data[i];
      end
      if (alt < -4 || weight > 70 || halves > 0) $stop;
      mask=255;
      count=0;
      for (int j=0;j<4;j++) begin
        mask &= m.data[j];
        if (m.data[j] & 8'h08) count++;
      end
      if ((mask & 8'hF0)!=8'h50 || count<2) $stop;
    end
    $display("FOLD_OK");
    $finish;
  end
endmodule
