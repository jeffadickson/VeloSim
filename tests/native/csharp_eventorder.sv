// Events, forced elements and delayed drivers around one time slot.
module t;
  event ev, asserted, pulse;
  logic [7:0] y = 0;
  bit ok;
  int passes = 0, failures = 0;
  logic early, during, late;
  logic [7:0] mem[0:3];
  logic clk = 0, q = 0;
  logic [3:0] val[0:2];

  always @(ev) y = 7;
  assert property (@asserted ok) passes++; else failures++;
  always @(posedge clk) q = 1;
  assign #4 val[1] = val[0];

  initial begin
    #1 ->ev;
    #1 if (y != 7) $stop;

    ->asserted;
    #1 ok = 1;
    #1 ->asserted;
    #1 if (passes != 1 || failures != 1) $stop;

    early = pulse.triggered;
    ->pulse;
    during = pulse.triggered;
    #1 late = pulse.triggered;
    if (early || !during || late) $stop;

    // A forced element ignores writes until the write after its release.
    mem[1] = 1;
    force mem[1] = 8'h5a;
    #1 mem[1] = 2;
    #1 if (mem[1] != 8'h5a) $stop;
    release mem[1];
    #1 if (mem[1] != 8'h5a) $stop;
    mem[1] = 3;
    #1 if (mem[1] != 3) $stop;

    // The second change replaces the first pending update.
    val[0] = 5;
    #2 val[0] = 6;
    #3 if (val[1] == 5) $stop;
    #2 if (val[1] != 6) $stop;

    fork
      #1 clk = 1;
      begin #1 #0 #1; if (q != 1) $stop; end
    join
    $display("EVENTORDER_OK");
    $finish;
  end
endmodule
