module t;
  logic clk = 0;
  int x = 0;
  always @(posedge clk) begin : seq_p
    x = 1;
  end
  initial begin
    #1;
    disable seq_p;
    $finish;
  end
endmodule
