// A force or procedural assign follows its expression, also within one time step.
module t;
  bit clk; always #5 clk = !clk;
  logic [3:0] a, n; logic [99:0] w; int i, src, dst; real r, rt; int cyc;
  logic [69:0] mem[2];
  initial begin
    r = 1.0; force a = r; if (a !== 4'd1) $stop;
    release a; r = 2.5; force a = r + 0.0; if (a !== 4'd3) $stop;
    r = 6.6; if (a !== 4'd7) $stop;
    release a; r = -2.5; force i = r; if (i !== -3) $stop;
    release i; force w = r + 5.0; if (w !== 100'd3) $stop;
    i = -4; force rt = i; if (rt != -4.0) $stop;
    // Blocking writes to a source reach the target before the next statement.
    src = 5; assign dst = src + 1; if (dst != 6) $stop;
    src = 9; if (dst != 10) $stop;
    deassign dst; src = 1; if (dst != 10) $stop;
    dst = 2; if (dst != 2) $stop;
  end
  always @(posedge clk) begin
    cyc <= cyc + 1;
    mem[1] <= 70'(cyc);
    // The nonblocking write above is queued before the force and committed after it.
    if (cyc == 2) force mem[1][65:64] = 2'b11;
    if (cyc == 3 && mem[1] !== {4'd0, 2'b11, 64'd2}) $stop;
    if (cyc == 4) begin
      if (mem[1] !== {4'd0, 2'b11, 64'd3}) $stop;
      release mem[1][65:64];
    end
    if (cyc == 6) begin
      if (mem[1] !== 70'd5) $stop;
      $write("FORCELIVE_OK\n"); $finish;
    end
  end
endmodule
