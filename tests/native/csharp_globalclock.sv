// $global_clock is the event of the global clocking in the module or an instance above it (IEEE 1800-2023 14.14).
module globalclock_part(input logic a, other);
  int ticks = 0, gclk = 0, own = 0;
  always @($global_clock) ticks++;
  always @(posedge other) begin
    if ($rose_gclk(a)) gclk++;
    if ($rose(a, @($global_clock))) own++;
  end
endmodule
module globalclock;
  logic clk = 0, other = 0, a = 0;
  int ticks = 0, spec = 0, bare = 0, plain = 0;
  always #5 clk = ~clk;
  always #7 other = ~other;
  global clocking g @(posedge clk); endclocking
  globalclock_part part(.*);
  assert property (@($global_clock) !$rose(a)) else spec++;
  assert property (@$global_clock !$rose(a)) else bare++;
  assert property (@(posedge clk) !$rose(a)) else plain++;
  always @(posedge clk) ticks++;
  always @(negedge clk) a <= ticks[1];
  initial begin
    #203 $write("GLOBAL_CLOCK %0d %0d %0d %0d %0d %0d", spec, bare, plain, part.ticks, part.gclk, part.own);
    $finish;
  end
endmodule
