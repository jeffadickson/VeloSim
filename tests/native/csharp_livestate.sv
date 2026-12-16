// A diamond of self-typed edges has one shared leaf. Bounds are
// local to each receiver. A failed leaf must leave every ancestor intact.
class Sample;
  rand Sample first, second;
  rand int x;
  int low, high;
  constraint window { x > low - 1; x <= high + 0; }
endclass
module t;
  Sample root, leaf;
  initial begin
    root=new;
    root.first=new;
    root.second=new;
    leaf=new;
    root.first.second=leaf;
    root.second.first=leaf;
    root.low=8; root.high=8;
    root.first.low=-7; root.first.high=-7;
    root.second.low=13; root.second.high=13;
    leaf.low=15; leaf.high=15;
    if (!root.randomize()) $stop;
    if (root.x!=8 || root.first.x!=-7 || root.second.x!=13 || leaf.x!=15) $stop;
    // An inline restriction applies only to the explicit receiver.
    if (!root.randomize() with { x==8; }) $stop;
    if (root.randomize() with { x==7; }) $stop;
    root.low=2; root.high=2;
    leaf.high=14;
    if (root.randomize()) $stop;
    if (root.x!=8 || root.first.x!=-7 || root.second.x!=13 || leaf.x!=15) $stop;
    leaf.low=4; leaf.high=4;
    root.first.second.rand_mode(0);
    if (!root.randomize()) $stop;
    if (root.x!=2 || leaf.x!=4) $stop;
    root.second.first.rand_mode(0);
    leaf.low=100;
    if (!root.randomize() || leaf.x!=4) $stop;
    root.first.second.rand_mode(1);
    if (root.randomize()) $stop;
    leaf.low=0;
    leaf.high=8;
    leaf.x.rand_mode(0);
    if (!root.randomize() || leaf.x!=4) $stop;
    // A strict bound on INT_MIN - 1 excludes the entire int domain.
    root.first.low=32'sh80000000;
    if (root.randomize() || root.x!=2 || root.first.x!=-7) $stop;
    $display("LIVE_STATE_OK");
    $finish;
  end
endmodule
