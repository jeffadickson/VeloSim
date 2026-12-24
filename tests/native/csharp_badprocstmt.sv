// The target of a procedural assign must be a whole variable or a concatenation
// of them (IEEE 1800-2023 10.6.1). A part of one must fail during C# elaboration.
module t;
  logic [3:0] a = 4'h0;
  logic b = 1'b1;
  initial begin
    assign a[1] = b;
    deassign a[1];
    $finish;
  end
endmodule
