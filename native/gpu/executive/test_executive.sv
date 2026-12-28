// Runs tests on hardware without a testbench: everything here is plain clocked logic, so thousands of copies fit side by side on a GPU.
//
// Time is counted in units, like the numbers behind # in a testbench. With each edge of clk the executive jumps to the next moment at which one of
// its clocks changes, a timer runs out or the reset ends, so that nothing is spent on the time between. Tests 0 to TESTS-1 follow each other, then they start
// again with another key. All that is random comes from the seed, so a copy can be repeated anywhere from its seed alone.
//
// What the user writes: the design, driven by `clocks` and `reset`, and logic at the edges of `clocks` that gives it inputs, compares its outputs, and sets
// `bad` for a wrong answer. That logic has to clear its own state, and `bad`, while `reset` is on. It sets `over` when the test is complete.
//   #10 x = 1;            a timer: arm[i] = 1 and delay[i] = 10. fired[i] comes 10 units later and stays until arm[i] goes off
//   always #7 clk = ~clk; half[c] = 7. first[c] is the time of the first edge
//   wait (y);             over = y, or a state machine that looks at y after each edge of a clock
package executive;
  function automatic logic [31:0] mix(input logic [31:0] x);
    logic [31:0] y;
    y = x ^ (x >> 16); y = y * 32'h7feb352d;
    y = y ^ (y >> 15); y = y * 32'h846ca68b;
    return y ^ (y >> 16);
  endfunction
endpackage

module test_executive import executive::*; #(parameter int TESTS = 1, parameter int CLOCKS = 1, parameter int TIMERS = 1)
  (input logic clk, input logic rst, input logic [31:0] seed,
   // Which test runs, and its random number. The inputs behind them may depend on both.
   output logic [7:0] test, output logic [31:0] key, output logic reset, output logic [31:0] now,
   input logic [CLOCKS-1:0][15:0] half, input logic [CLOCKS-1:0][15:0] first, input logic [15:0] reset_for, input logic [31:0] limit,
   output logic [CLOCKS-1:0] clocks,
   input logic [TIMERS-1:0] arm, input logic [TIMERS-1:0][15:0] delay, output logic [TIMERS-1:0] fired,
   input logic over, input logic bad, input logic [31:0] checked,
   // For the program that runs all copies: --gpu-fail fail --gpu-count checks --gpu-keep failed_test,failed_at
   output logic fail, output logic done, output logic [31:0] checks, output logic [31:0] failed_test, output logic [31:0] failed_at);

  logic begins;                          // For one edge of clk between two tests
  logic [23:0] round;                    // How often all tests have run
  logic [CLOCKS-1:0][15:0] left;         // Until each clock changes
  logic [TIMERS-1:0][15:0] waits;        // Until each timer runs out, if it runs
  logic [TIMERS-1:0] runs;
  logic [TIMERS-1:0][15:0] rest;
  logic [15:0] step, held;

  always_comb begin
    step = reset ? held : 16'hffff;
    for (int c = 0; c < CLOCKS; c++) if (left[c] < step) step = left[c];
    for (int i = 0; i < TIMERS; i++) begin
      rest[i] = runs[i] ? waits[i] : delay[i];
      if (arm[i] && !fired[i] && rest[i] < step) step = rest[i];
    end
  end

  wire late = now >= limit;              // The test hangs
  wire wrong = !reset && (bad || late);
  wire ends = wrong || (!reset && over);

  always_ff @(posedge clk)
    if (rst) begin
      begins <= 1'b1; test <= '0; round <= '0; key <= mix(seed); reset <= 1'b1; clocks <= '0; fired <= '0; runs <= '0; now <= '0;
      fail <= 1'b0; done <= 1'b0; checks <= '0; failed_test <= '0; failed_at <= '0;
    end else if (begins) begin
      begins <= 1'b0; left <= first; held <= reset_for; now <= '0;
    end else if (ends) begin
      begins <= 1'b1; reset <= 1'b1; clocks <= '0; fired <= '0; runs <= '0;
      checks <= checks + checked;
      key <= mix(key + 32'h6a09e667);
      if (wrong && !fail) begin fail <= 1'b1; failed_test <= {round, test}; failed_at <= now; end
      if (32'(test) == TESTS - 1) begin test <= '0; round <= round + 1'b1; done <= 1'b1; end
      else test <= test + 1'b1;
    end else begin
      now <= now + 32'(step);
      if (reset) begin held <= held - step; reset <= held != step; end
      for (int c = 0; c < CLOCKS; c++)
        if (left[c] == step) begin clocks[c] <= !clocks[c]; left[c] <= half[c]; end
        else left[c] <= left[c] - step;
      for (int i = 0; i < TIMERS; i++) begin
        runs[i] <= arm[i];
        waits[i] <= rest[i] - step;
        if (!arm[i]) fired[i] <= 1'b0;
        else if (rest[i] == step) fired[i] <= 1'b1;
      end
    end
endmodule
