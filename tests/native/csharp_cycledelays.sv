// Cycle delay bounds are constant expressions.
module t;
  bit clk; always #5 clk = !clk;
  localparam N = 2;
  logic [1:0] val = 0; int cyc, p1, f1, p2, f2, p3, f3;
  assert property (@(posedge clk) ##1 val == 1 ##2 val == 3 ##(1+2) val == 2) p1++; else f1++;
  assert property (@(posedge clk) ##1 val == 1 ##2 val == 3 ##3 val == 2) p2++; else f2++;
  assert property (@(posedge clk) ##1 val == 1 ##N val == 3 ##[1:N+1] val == 2) p3++; else f3++;
  always @(posedge clk) begin
    cyc++; val++;
    if (cyc == 30) begin
      if (p1 != 6 || f1 != 21 || p2 != p1 || f2 != f1 || p3 != p1 || f3 != f1) $stop;
      $display("CYCLEDELAYS_OK"); $finish;
    end
  end
endmodule
