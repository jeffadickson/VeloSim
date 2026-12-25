// Logic drives one bit of a vector and a clocked process another one. The logic runs again between the
// process and the commit, because the process also starts a second clock. It must not undo the update.
module pipe #(parameter int W = 2) (input logic clk, ready, input logic [W-1:0] in, output logic [W-1:0] out);
  logic [0:1][W-1:0] stage;
  assign stage[0] = in;
  always_ff @(posedge clk) stage[1] <= ready ? stage[0] : stage[1];
  assign out = stage[1];
endmodule

module Case;
  logic clk = 0, half = 0, ready = 1;
  logic [1:0] small_in = 0, small_out;
  logic [79:0] wide_in = 0, wide_out;
  int unsigned n = 0, late = 0, errors = 0;
  pipe #(1) bit_pipe (.clk, .ready, .in(small_in[0]), .out(small_out[0]));
  pipe #(1) other_pipe (.clk, .ready, .in(small_in[1]), .out(small_out[1]));
  pipe #(80) wide_pipe (.clk, .ready, .in(wide_in), .out(wide_out));
  always #5 clk = ~clk;
  // Blocking: the inputs change in the same step as the clock, before the pipes' updates.
  always @(posedge clk) half = ~half;
  always @(posedge half) late <= late + 1;
  always @(clk) if (clk) #0 begin
    n = n + 1;
    small_in = 2'(n >> 1);
    wide_in = {16'(n), 64'(n) * 64'h0123_4567_89ab_cdef};
  end
  logic [1:0] want_small = 0;
  logic [79:0] want_wide = 0;
  always @(posedge clk) begin
    want_small <= small_in;
    want_wide <= wide_in;
  end
  always @(negedge clk) if (small_out !== want_small || wide_out !== want_wide) errors = errors + 1;
  initial begin
    #1003;
    if (errors == 0 && late == 50 && n == 100) $display("PARTLYDRIVEN_OK");
    else $display("PARTLYDRIVEN_BAD %0d %0d %0d", errors, late, n);
    $finish;
  end
endmodule
