// A losing prefix must leave both the length and the aliased child unchanged.
class Item;
  rand int number;
endclass
class Retained;
  rand Item children[];
  constraint c {
    children.size()==3;
    foreach (children[i]) {
      children[i].number>=2;
      children[i].number<6;
    }
  }
endclass
module t;
  Retained p;
  Item child;
  int seen;
  initial begin
    p=new();
    p.children=new[4];
    p.children[0]=new;
    p.children[1]=p.children[0];
    p.children[0].number=41;
    if (p.randomize()) $stop;
    if (p.children.size()!=4 || p.children[0].number!=41) $stop;
    child=new();
    child.number=11;
    p.children[2]=child;
    child.number.rand_mode(0);
    if (p.randomize()) $stop;
    if (p.children.size()!=4 || p.children[0].number!=41) $stop;
    child.number.rand_mode(1);
    p.srandom(391001);
    repeat(128) begin
      if (!p.randomize()) $stop;
      if (p.children.size()!=3 || p.children[0]!=p.children[1]) $stop;
      foreach (p.children[i]) begin
        if (p.children[i].number<2 || p.children[i].number>=6) $stop;
        seen++;
      end
    end
    if (seen!=384) $stop;
    p.children=new[2];
    if (p.randomize() || p.children.size()!=2) $stop;
    $display("RETAINED_OK");
    $finish;
  end
endmodule
