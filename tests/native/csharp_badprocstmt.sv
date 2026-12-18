// Unsupported procedural assign/deassign statements must fail honestly during C# elaboration.
module t;
  logic a = 1'b0, b = 1'b1;
  initial begin
    assign a = b;
    deassign a;
    $finish;
  end
endmodule
