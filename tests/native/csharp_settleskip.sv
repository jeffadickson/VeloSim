// Combinational logic settles again only after something it reads has changed.
// Every way to change it must still reach it at once.
module gate(input logic clk, en, output logic gclk);
  logic held;
  // The gated clock hangs on the clock and on a latch.
  always_latch if (!clk) held = en;
  assign gclk = clk & held;
endmodule
// Nothing drives these outputs but constants.
module tied(output logic [3:0] fixed, output logic [7:0] wider);
  assign fixed[1:0] = 2'b10;
  assign fixed[3:2] = 2'b01;
  assign wider = {fixed, ~fixed};
endmodule
module t;
  logic clk = 0, en = 0, gclk;
  logic [7:0] a = 0, b = 0, count = 0, gated = 0, blocked = 0;
  logic [7:0] sum, twice, picked, from_blocked, from_mem;
  logic [7:0] mem [0:3];
  logic [1:0] at = 0;
  logic divided = 0;
  logic [7:0] slow = 0;
  logic flag;
  int errors = 0;
  logic [3:0] fixed;
  logic [7:0] wider;
  // Two unrelated clocks, and logic that hangs on both.
  logic other = 0;
  logic [7:0] ours = 0, theirs = 0, plus_one, plus_two, both;
  tied fixture(.fixed, .wider);
  always #7 other = ~other;
  always @(posedge other) theirs <= theirs + 1;
  always @(negedge clk) ours <= ours + 1;
  assign plus_one = theirs + 1;
  assign plus_two = plus_one + 1;
  assign both = plus_two ^ ours;
  gate g(.clk, .en, .gclk);
  assign sum = a + b;
  assign twice = {sum[6:0], 1'b0};
  assign from_blocked = blocked + 8'd1;
  assign from_mem = mem[at];
  // The clock overrides a default.
  always_comb begin
    picked = a;
    if (clk) picked = b;
  end
  // Only the default reads anything but the clock.
  always_comb begin
    flag = count[0];
    if (clk) flag = 1;
  end
  function automatic void check(input logic [7:0] got, want, input int line);
    if (got !== want) begin errors++; $display("line %0d: %0h, not %0h", line, got, want); end
  endfunction
  task set_b(input logic [7:0] v); b = v; endtask
  always #20 clk = ~clk;
  always @(posedge clk) count <= count + 1;
  always @(posedge clk) blocked = blocked + 2;
  always @(posedge clk) divided = ~divided;
  always @(posedge divided) slow <= slow + 1;
  always @(posedge gclk) gated <= gated + 1;
  always @(posedge clk) if (count == 4) mem[1] <= 8'h77;
  // Every moment both domains must agree with their registers.
  always @(clk or other) begin
    #1;
    check(plus_two, theirs + 8'd2, `__LINE__);
    check(both, (theirs + 8'd2) ^ ours, `__LINE__);
  end
  always @(from_blocked) if (from_blocked[0] != 1) errors++;
  initial begin
    for (int i = 0; i < 4; i++) mem[i] = 8'(i);
    // Writes from the process itself, a task and an array store.
    a = 1; #1 check(sum, 1, `__LINE__);
    a = 2; b = 3; #1 check(twice, 10, `__LINE__);
    set_b(7); #1 check(sum, 9, `__LINE__);
    at = 2; #1 check(from_mem, 2, `__LINE__);
    mem[2] = 9; #1 check(from_mem, 9, `__LINE__);
    @(posedge clk); #1;
    check(picked, 7, `__LINE__); check(flag, 1, `__LINE__); check(from_blocked, 3, `__LINE__);
    @(negedge clk); #1;
    check(picked, 2, `__LINE__); check(flag, 1, `__LINE__);
    en = 1;
    @(posedge clk); #1 check(gated, 1, `__LINE__);
    en = 0; #1 check(gated, 1, `__LINE__);
    @(negedge clk); #1 check(flag, 0, `__LINE__);
    at = 1;
    repeat (4) @(posedge clk);
    #1 check(from_mem, 8'h77, `__LINE__); check(gated, 1, `__LINE__);
    check(count, 6, `__LINE__); check(slow, 3, `__LINE__);
    fork
      begin a = 8'h10; #1 a = 8'h20; end
      begin #1 b = 8'h01; end
    join
    #1 check(sum, 8'h21, `__LINE__);
    check(wider, 8'h69, `__LINE__);
    if (theirs < 10 || ours < 4) errors++;
    if (errors == 0) $display("SKIP_OK");
    $finish;
  end
endmodule
