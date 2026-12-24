// disable iff ends an attempt when its condition is true at a clock edge or only between two.
module t;
  bit clk; always #5 clk = !clk;
  int cyc, p, f, g, p2, p3; bit rst;
  // The clock tick that samples cyc as 9 makes it 10, which the condition already sees (IEEE 1800-2023 16.12).
  assert property (@(posedge clk) disable iff (cyc < 10) 1'b1) p++;
  // A pulse between two clock edges ends the attempt that would fail.
  assert property (@(posedge clk) disable iff (rst) cyc == 14 |-> ##2 1'b0) else g++;
  assert property (@(posedge clk) disable iff (rst) cyc == 24 |-> ##2 1'b0) else f++;
  cover property (@(posedge clk) disable iff (rst) cyc == 14 ##2 1'b1) p2++;
  cover property (@(posedge clk) disable iff (rst) cyc == 24 ##2 1'b1) p3++;
  always @(posedge clk) begin
    cyc <= cyc + 1;
    if (cyc == 15) begin #2 rst = 1; #1 rst = 0; end
  end
  always @(posedge clk) begin
    if (cyc == 32) begin
      if (p != 32 - 9 || g != 0 || f != 1 || p2 != 0 || p3 != 1) begin $display("%0d %0d %0d %0d %0d", p, g, f, p2, p3); $stop; end
      $display("DISABLEIFF_OK"); $finish;
    end
  end
endmodule
