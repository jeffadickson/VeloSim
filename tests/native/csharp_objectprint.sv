// Class handles print their source type and members, inherited ones too.
class Base; int b = 1; endclass
class Sub extends Base; int s = 2; endclass
class Holder;
  string name = "n";
  real r = 1.5;
  Base child;
  bit [15:0] arr[2];
endclass
module t;
  Holder h;
  Sub s;
  int bounded[$:3], dynamic[], fixed[3:1], map[*];
  for (genvar i = 1; i < 2; i++) begin
    initial if ($sformatf("%m") != "top.t.genblk1[1]") $stop;
  end
  initial begin
    h = new;
    s = new;
    h.child = s;
    $display("%p", h);
    if ($typename(bounded) != "int$[$:3]" || $typename(dynamic) != "int$[]") $stop;
    if ($typename(fixed) != "int$[3:1]" || $typename(map) != "int$[*]") $stop;
    $display("OBJECTPRINT_OK");
    $finish;
  end
endmodule
