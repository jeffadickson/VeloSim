// A nested child named shadow cannot be reached from the design root.
module Child;
  bit value;
endmodule
module Tap;
  Child shadow();
  initial begin
    if ($root.shadow.value) $stop;
    $finish;
  end
endmodule
module t;
  Tap u();
endmodule
