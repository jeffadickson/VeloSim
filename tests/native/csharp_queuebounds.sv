// VSIM-M10-QUAL-218. The selector has one legal value on the
// true branch and three on the false branch when limits.size()==2.
class Q;
  int limits[$]={7,8};
  int flags[$];
  rand int v;
  rand bit sel;
  constraint bounds {
    if (sel==1) {
      foreach(flags[i]) flags[i]>0;
      foreach(limits[i]) v>i;
      v<3;
    } else {
      v> -4;
      foreach(limits[i]) v<i;
    }
  }
endclass
module t;
  Q p;
  int yes;
  initial begin
    p=new;
    p.srandom(320001);
    repeat (4096) begin
      if (!p.randomize()) $stop;
      if (p.sel) begin
        if (p.v!=2) $stop;
        yes++;
      end else if (p.v< -3 || p.v>=0) $stop;
    end
    if (yes<810 || yes>1240) $stop;
    p.flags.push_back(-1);
    repeat (32) begin
      if (!p.randomize() || p.sel!=0 || p.v>=0) $stop;
    end
    p.sel=1;
    p.sel.rand_mode(0);
    p.v=42;
    if (p.randomize() || p.v!=42) $stop;
    p.flags[0]=2;
    if (!p.randomize() || p.v!=2) $stop;
    p.limits.push_back(9);
    if (p.randomize() || p.v!=2) $stop;
    if (p.limits[0]!=7 || p.limits[1]!=8 || p.limits[2]!=9 || p.flags[0]!=2) $stop;
    $display("QUEUE_BOUNDS_OK");
    $finish;
  end
endmodule
