// VSIM-M10-QUAL-210. Activation belongs to the declaration.
// Conflicting pins make inactive constraints observable without statistics.
class Settings;
  static rand bit [3:0] x;
  rand bit [3:0] y;
  static constraint shared_rule { y==5; }
  constraint instance_rule { y==9; }
endclass
class Partial;
  static rand bit [3:0] selected;
  rand bit [3:0] sibling;
  constraint pins { selected==3; sibling==7; }
endclass
module t;
  Settings a,b,c;
  Partial p;
  initial begin
    a=new;
    b=new;
    a.y=12;
    if (a.randomize() || a.y!=12) $stop;
    b.instance_rule.constraint_mode(0);
    if (!a.instance_rule.constraint_mode() || b.instance_rule.constraint_mode()) $stop;
    if (!b.randomize() || b.y!=5) $stop;
    b.shared_rule.constraint_mode(0);
    if (a.shared_rule.constraint_mode() || !a.randomize() || a.y!=9) $stop;
    a.x.rand_mode(0);
    c=new;
    if (c.shared_rule.constraint_mode() || c.x.rand_mode() || !c.instance_rule.constraint_mode()) $stop;
    c.shared_rule.constraint_mode(1);
    if (!b.shared_rule.constraint_mode() || !b.randomize() || b.y!=5) $stop;
    p=new;
    p.selected.rand_mode(0);
    p.selected=1;
    p.sibling=4;
    if (p.randomize(selected) || p.selected!=1 || p.sibling!=4) $stop;
    p.sibling=7;
    if (!p.randomize(selected) || p.selected!=3 || p.sibling!=7) $stop;
    if (p.selected.rand_mode() || !p.sibling.rand_mode()) $stop;
    $display("SHARED_MODE_OK");
    $finish;
  end
endmodule
