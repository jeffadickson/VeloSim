class Item;
  int value;
endclass
class Box;
  Item members[$];
  function new(Item item);
    members = {item};
  endfunction
endclass
module t;
  int q[$], d[];
  int i, value;
  string words[$];
  Box b;
  Item it;
  initial begin
    it = new;
    b = new(it);
    it.value = 37;
    if (b.members.size() != 1 || b.members[0].value != 37) $stop;
    q = {13};
    d = {q};
    q = {q};
    if (q.size()!=1 || d.size()!=1 || q[0]!=13 || d[0]!=13) $stop;
    $display("single %0d %0d %0d", b.members[0].value, q[0], d[0]);
    // Deterministic recurrence exercises empty splices and self-aliasing.
    value = 2238;
    for (i=0; i<128; i++) begin
      value = (value * 109 + 89) & 65535;
      q = {value};
      d = {q};
      q = {q};
      if (q.size()!=1 || d.size()!=1 || d[0]!=value || q[0]!=value) $stop;
      q = {};
      d = {q};
      if (d.size()!=0) $stop;
    end
    words = {"map"};
    if (words.size()!=1 || words[0]!="map") $stop;
    $display("checked %0d",i);
    $finish;
  end
endmodule
