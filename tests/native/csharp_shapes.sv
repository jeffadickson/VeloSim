// Check values before the first draw as well as all lanes after it.
class Leaf;
  rand int x;
endclass
class Fields;
  typedef struct { rand bit [7:0] lanes[4]; } Bundle;
  typedef struct { rand int a; rand int b; } Pair;
  rand Bundle rec;
  rand Pair pairs[2];
  rand Pair grid[][];
  rand bit [2:0][15:0] data[2][3];
  rand Leaf one[];
  rand Leaf two[];
  function new();
    rec='{'{default: 'h5a}};
    pairs='{'{default: 42},'{default: 17}};
    data='{'{default:'{default:'h1234}},'{default:'{default:'h4321}}};
    grid=new[2];
    grid[0]=new[3];
    grid[1]=new[1];
    one=new[2];
    two=new[3];
    one[0]=new;
    two[1]=new;
    two[2]=one[0];
  endfunction
  function void verify();
    int visited;
    int seen;
    int left;
    int right;
    visited=0;
    seen=0;
    left=one[0].x;
    right=two[1].x;
    foreach(rec.lanes[i]) begin
      if (rec.lanes[i]!=8'h5a) $stop;
      visited++;
    end
    if (pairs[0].a!=42 || pairs[0].b!=42 || pairs[1].a!=17 || pairs[1].b!=17) $stop;
    foreach (data[i]) foreach (data[i][j]) begin
      if (i==0 && data[i][j]!=48'h123412341234) $stop;
      if (i==1 && data[i][j]!=48'h432143214321) $stop;
      visited++;
    end
    if (visited!=10) $stop;
    repeat(32) begin
      if (!this.randomize()) $stop;
      if (one[1]!=null || two[0]!=null || two[2].x!=one[0].x) $stop;
      if (one[0].x!=left) seen |= 1;
      if (two[1].x!=right) seen |= 2;
      if (pairs[0].a!=42 && pairs[0].b!=42) seen |= 4;
      if (data[1][2] > 48'h0000ffffffff) seen |= 8;
      foreach(grid[i,j]) begin
        if (grid[i][j].a!=0 && grid[i][j].b!=0) seen |= 16;
        visited++;
      end
      foreach(rec.lanes[i]) if (rec.lanes[i]!=8'h5a) seen |= 32 << i;
    end
    if (seen!=511 || visited!=138) $stop;
  endfunction
endclass
class Wide;
  rand bit [3:0][2:0][15:0] data;
  function new();
    data='{default:'{default:'{default:'h1}}};
  endfunction
  function void verify();
    bit [191:0] flat;
    if (data!=192'hffffffffffffffffffffffffffffffffffffffffffffffff) $stop;
    if (!this.randomize()) $stop;
    flat=data;
    if (flat[191:128]==0 || flat[127:64]==0 || flat[63:0]==0) $stop;
  endfunction
endclass
module t;
  Fields f;
  Wide w;
  initial begin
    f=new();
    f.srandom(382001);
    f.verify();
    w=new();
    w.srandom(382002);
    w.verify();
    $display("SHAPES_OK");
    $finish;
  end
endmodule
