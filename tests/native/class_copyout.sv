// VSIM-M10-QUAL-016. Both task and function casts must preserve a failed destination.
class Base;
  int value;
endclass
class Child extends Base;
endclass
task make(output Child dst);
  dst = new;
  dst.value = 13;
endtask
module t;
  Child q[$];
  Child x;
  Base b;
  Base wrong;
  initial begin
    automatic Child slots[] = new[3];
    make(q[0]);
    if (q.size() != 1) $fatal;
    make(q[1]);
    if (q.size() != 2) $fatal;
    x = new;
    x.value = 57;
    b = x;
    $cast(slots[1], b);
    if (slots[1] == null) $fatal;
    if (!$cast(slots[2], b)) $fatal;
    wrong = new;
    if ($cast(slots[2], wrong)) $fatal;
    if (slots[2] == null) $fatal;
    if ($test$plusargs("badcast")) $cast(slots[2], wrong);
    $display("stored=%0d,%0d,%0d,%0d", q[0].value, q[1].value, slots[1].value, slots[2].value);
    $finish;
  end
endmodule
