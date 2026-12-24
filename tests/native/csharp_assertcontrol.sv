// The control types of $assertcontrol and the tasks named after them (IEEE 1800-2023 20.11).
module t;
  bit clk; always #5 clk = !clk;
  int p, f, cp, cf;
  assert property (@(posedge clk) 1'b1) cp++; else $stop;
  assert property (@(posedge clk) 1'b0) $stop; else cf++;
  task check(int ep, int ef);
    p = 0; f = 0;
    assert (1) p++; else $stop;
    assert (0) $stop; else f++;
    if (p != ep || f != ef) begin $display("%0t got %0d %0d", $time, p, f); $stop; end
  endtask
  task clocks(int ep, int ef);
    cp = 0; cf = 0;
    @(posedge clk); #1;
    if (cp != ep || cf != ef) begin $display("%0t got %0d %0d", $time, cp, cf); $stop; end
  endtask
  initial begin
    #1; check(1, 1); clocks(1, 1);
    $assertcontrol(4); check(0, 0); clocks(0, 0);
    $assertcontrol(3); check(1, 1); clocks(1, 1);
    $assertpassoff; check(0, 1); clocks(0, 1);
    $assertnonvacuouson; check(1, 1); clocks(1, 1);
    $assertfailoff; check(1, 0); clocks(1, 0);
    $assertfailon; $assertvacuousoff; check(1, 1); clocks(1, 1);
    $assertcontrol(1); $assertoff; check(1, 1); clocks(1, 1);   // locked
    $assertcontrol(2); $assertoff; check(0, 0); clocks(0, 0);
    $asserton;
    $assertcontrol(4, 2); check(0, 0); clocks(1, 1);            // immediate assertions only
    $assertcontrol(3, 2); $assertcontrol(4, 1, 1); check(1, 1); clocks(0, 0);
    $assertcontrol(3, 1, 2); clocks(0, 0);                      // cover directives only
    $display("ASSERTCONTROL_OK"); $finish;
  end
endmodule
