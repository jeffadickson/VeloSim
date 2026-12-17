// Unsupported procedural statements must fail honestly during C# elaboration.
module t;
  event ev1, ev2;
  logic a = 1'b0, b = 1'b1;
  initial begin
    assign a = b;
    deassign a;
    -> ev1;
    ->> ev2;
    wait_order(ev1, ev2);
    $finish;
  end
endmodule
