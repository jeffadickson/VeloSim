// VSIM-M10-QUAL-148. Differential probes, one CASE per compilation.
// Keep identical names in caller and receiver to make scope mistakes visible.
class Leaf;
  rand int value;
  constraint bounds { value inside {[0:10]}; }
endclass

class Owner;
  rand int field;
  int wanted = 97;
`ifdef ACTIVE_CHILD
  rand Leaf child;
`else
  Leaf child;
`endif
  function new();
    child = new;
  endfunction
endclass

module t;
  Owner obj;
  int wanted;
  initial begin
    obj = new;
    wanted = 7;
    repeat (8) begin
      obj.child.value = 77;
      obj.field = 91;
`ifdef ACTIVE_CHILD
      if (obj.randomize() == 0) $stop;
      if (obj.child.value < 0 || obj.child.value > 10) $stop;
`elsif CHILD_QUALIFIED
      if (obj.child.randomize() with { obj.child.value < 3; } == 0) $stop;
      if (obj.child.value < 0 || obj.child.value >= 3 || obj.field != 91) $stop;
`elsif CHILD_RELATIVE
      if (obj.child.randomize() with { value < 3; } == 0) $stop;
      if (obj.child.value < 0 || obj.child.value >= 3 || obj.field != 91) $stop;
`elsif CALLER_INPUT
      if (obj.randomize() with { field == local::wanted; } == 0) $stop;
      if (obj.field != 7 || obj.child.value != 77) $stop;
`elsif RECEIVER_INPUT
      if (obj.randomize() with { field == wanted; } == 0) $stop;
      if (obj.field != 97 || obj.child.value != 77) $stop;
`elsif GUARDED_FIELD
      if (obj.randomize() with { if (wanted == 97) field == 11; } == 0) $stop;
      if (obj.field != 11 || obj.child.value != 77) $stop;
`elsif FIELD_LITERAL
      if (obj.randomize() with { field == 11; } == 0) $stop;
      if (obj.field != 11 || obj.child.value != 77) $stop;
`else
      $fatal(1, "Choose one probe");
`endif
    end
    $display("object path checked");
    $finish;
  end
endmodule
