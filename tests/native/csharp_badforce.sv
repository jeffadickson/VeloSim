// Dynamic-RHS slice force must fail honestly even without #delay statements.
module t;
  logic [3:0] a = 4'b0000;
  logic [3:0] b = 4'b1010;
  initial begin
    force a[1:0] = b[1:0];
    $finish;
  end
endmodule
