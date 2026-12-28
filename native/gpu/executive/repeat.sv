// Repeats one copy in any simulator, with its seed: +seed=N +cycles=N. Says which test failed and when. Waveforms show the rest.
module repeat_one;
  logic clk = 0, rst = 1;
  logic [31:0] seed = 1, cycles = 100000, checks, failed_test, failed_at;
  logic fail, done;
`ifndef BROKEN
  `define BROKEN 0
`endif
  queue_test #(.BROKEN(`BROKEN)) t (.*);
  always #5 clk = ~clk;
  initial begin
    if ($value$plusargs("seed=%d", seed)) $display("seed %0d", seed);
    if ($value$plusargs("cycles=%d", cycles)) $display("cycles %0d", cycles);
    #40 rst = 0;
    fork
      repeat (cycles) @(negedge clk);
      wait (fail);
    join_any
    if (fail) $display("FAIL test %0d of round %0d at time %0d, after %0d checks", failed_test[7:0], failed_test[31:8], failed_at, checks);
    else $display("PASS %0d checks", checks);
    $finish;
  end
endmodule
