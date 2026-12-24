// VSIM-M10-QUAL-015. A cast aliases an object, and array writes persist.
class Base;
  int value;
endclass
class Child extends Base;
  int tag;
endclass
module t;
  Base result;
  Child a, b, same;
  Child items[2];
  bit choose;
  initial begin
    a = new;
    b = new;
    a.value = 17;
    b.value = 23;
    same = Child'(a);
    if (same == null) $fatal;
    same.value = 42;
    result = Base'(a);
    if (result == null) $fatal;
    $display("alias=%0d,%0d",a.value,result.value);
    choose = 0;
    result = choose ? a : b;
    if (result == null) $fatal;
    $display("right=%0d",result.value);
    choose = 1;
    result = choose ? a : null;
    if (result == null) $fatal;
    $display("left=%0d",result.value);
    result = choose ? null : b;
    if (result != null) $fatal;
    $display("null");
    for (int i = 0; i < 2; i++) begin
      items[i] = new;
      if (items[i] == null) $fatal;
      items[i].tag = 10 + i;
    end
    $display("array=%0d,%0d", items[0].tag, items[1].tag);
    $finish;
  end
endmodule
