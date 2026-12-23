// VSIM-M10-QUAL-240. Check-only activation must preserve every key,
// sequence element and scalar regardless of whether the constraint holds.
class Leaf;
  rand int x;
  int low, calls;
  constraint floor { x > low; }
  function void pre_randomize(); calls++; endfunction
endclass
class Bag;
  rand Leaf child;
  rand int map[*];
  rand int dict[string];
  rand int q[$];
  rand int fixed_data[2];
  rand int data[];
  rand int score;
  int limit;
  int starts, finishes;
  constraint gate { score < limit; }
  function void pre_randomize(); starts++; endfunction
  function void post_randomize(); finishes++; endfunction
endclass
module t;
  Bag b;
  initial begin
    b=new;
    b.limit=1;
    if (!b.randomize(null) || b.map.num()!=0 || b.data.size()!=0) $stop;
    b.child=new;
    if (b.child.randomize(null) || b.child.calls!=1) $stop;
    b.map[8'shff]=19;
    if (b.map[8'hff]!=19 || b.map.exists(64'hffffffffffffffff)) $stop;
    b.map[32'hff]=27;
    b.map[64'h1000000ff]=31;
    b.dict["k"]=-4;
    b.q.push_back(32);
    b.fixed_data[1]=77;
    b.data=new[2];
    b.data[1]=-12;
    b.score=2;
    if (b.randomize(null) || b.score!=2) $stop;
    b.score=-1;
    if (!b.randomize(null) || b.score!=-1) $stop;
    if (b.map.num()!=2 || b.map[255]!=27 || b.map[64'h1000000ff]!=31) $stop;
    if (b.dict.num()!=1 || b.dict["k"]!=-4) $stop;
    if (b.q.size()!=1 || b.q[0]!=32 || b.fixed_data[1]!=77) $stop;
    if (b.data.size()!=2 || b.data[1]!=-12) $stop;
    if (b.starts!=3 || b.finishes!=2) $stop;
    if (b.child.calls!=1 || b.child.x!=0) $stop;
    b.child.x=1;
    if (!b.child.randomize(null) || b.child.calls!=2) $stop;
    b.map.delete(8'shff);
    if (b.map.exists(255) || b.map.num()!=1 || b.map[64'h1000000ff]!=31) $stop;
    $display("WILDCARD_STATE_OK");
    $finish;
  end
endmodule
