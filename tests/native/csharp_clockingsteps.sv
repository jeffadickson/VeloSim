// The regions that a clocking block uses (IEEE 1800-2023 4.4, 14.4, 14.13, 14.16). At its event:
// - Inputs with #1step have the value from before the time step, inputs with #0 the one after the nonblocking updates.
// - Processes that wait for the block, or for one of its inputs, wake after that.
// - Then the outputs get their values, after their own delay. That holds in every kind of block, task and function.
// The event of `sync` occurs twice in some time steps, and then all of it happens twice.
// The simulator Verilator 5.050 prints the same lines, but in one time step sometimes in another order.
module t;
  // Each group wakes the next one in the same time step.
  logic genclk = 0, a = 0, b = 1, c = 0, x = 0, y = 0, z = 0, on = 0;
  clocking sync @(posedge genclk);
    input #0 a, y;
    input #1step b;
    output #0 x;
    output #2 z;
  endclocking
  always @(posedge genclk) if (on) begin $display("%0t posedge", $time); a = ~a; c <= ~c; end
  always @sync if (on) $display("%0t sync.a=%b sync.b=%b c=%b", $time, sync.a, sync.b, c);
  always @sync.y if (on) $display("%0t sync.y=%b", $time, sync.y);
  always @sync.a if (on) b = x;
  always @b if (on) begin $display("%0t b=%b", $time, b); if (b == 0) genclk = ~genclk; end
  always @(posedge genclk) if (on) sync.x <= ~x;
  always @x if (on) begin $display("%0t x=%b", $time, x); y = x; end
  always @y if (on && y == 1) genclk = ~genclk;
  always @(posedge genclk) if (on) sync.z <= ~z;
  always @z if (on) $display("%0t z=%b", $time, z);

  logic clk = 0, d = 0, e = 0, f = 0, g = 0;
  logic [3:0] v = 0, n = 0;
  clocking cb @(posedge clk);
    output #2 d, e;
    output #0 f, v;
    output #1 g;
  endclocking
  task drive(input logic value); cb.e <= value; endtask
  function void set(input logic value); cb.f <= value; endfunction
  always_ff @(posedge clk) cb.d <= ~d;
  always @(posedge clk) begin
    n = n + 1;
    drive(n[0]);
    set(n[1]);
    if (n > 1) cb.v[n[1:0]] <= 1;
  end
  always @(negedge clk) cb.g <= n[0]; // At the next event, and 1 later
  always @(posedge clk or negedge clk) #3 $display("%0t d=%b e=%b f=%b g=%b v=%b", $time, d, e, f, g, v);
  always @(posedge clk) #1 $display("%0t d=%b e=%b f=%b", $time, d, e, f);

  initial begin
    #1 on = 1;
    repeat (3) begin #6 genclk = 1; #4 genclk = 0; end
    on = 0;
    repeat (8) #5 clk = ~clk;
    #4 $finish;
  end
endmodule
