// An initial block gives a latch its start value after the logic was settled. The latch has to store again then.
module arbiter #(parameter int STEP = 1) (input logic clk, input logic [7:0] ready, input logic [7:0][2:0] want,
                                          input logic [7:0][20:0] data, output logic [7:0][20:0] out, output logic [7:0] valid,
                                          output logic [31:0] seen);
  logic [7:0][2:0] last = '0, grant;
  logic [7:0] taken, held;
  initial held = '0;
  always_comb begin
    taken = '0;
    for (int o = 0; o < 8; o++) begin
      valid[o] = 0;
      grant[o] = '0;
      for (int k = 1; k <= 8; k++) begin
        automatic int i = (int'(last[o]) + k * STEP) % 8;
        if (!valid[o] && ready[i] && !taken[i] && int'(want[i]) == o) begin valid[o] = 1; grant[o] = 3'(i); end
      end
      out[o] = data[grant[o]];
      if (valid[o]) taken[grant[o]] = 1;
    end
  end
  // Alone in its cell: nothing here reads what the initial block stores.
  always_latch if (|valid) held = taken;
  // The latch is open until the nonblocking stores of the start, so it takes its input once.
  logic open = 1;
  logic [7:0] later;
  initial later = 8'h77;
  initial open <= 0;
  always_latch if (open) later <= {want[7:5], 1'b1} + ready;
  always_ff @(posedge clk) begin
    for (int o = 0; o < 8; o++) if (valid[o]) last[o] <= grant[o];
    seen <= {seen[30:0], seen[31]} ^ {held, valid, taken ^ later, ready};
  end
endmodule

module csharp_startlatch;
  localparam int N = 12;
  logic clk = 0;
  logic [31:0] seed = 32'h1357_9bdf;
  logic [7:0] ready [0:N-1];
  logic [7:0][2:0] want [0:N-1];
  logic [7:0][20:0] data [0:N-1], out [0:N-1];
  logic [7:0] valid [0:N-1];
  logic [31:0] seen [0:N-1], hash = 0;
  for (genvar n = 0; n < N; n++) begin : unit
      arbiter #(n == N - 1 ? 3 : 1) one (.clk, .ready(ready[n]), .want(want[n]), .data(data[n]), .out(out[n]), .valid(valid[n]), .seen(seen[n]));
    // Each unit works on what the one before it has counted.
    assign ready[n] = seed[n +: 8], want[n] = seen[(n + 1) % N][23:0] ^ seed[24:1], data[n] = {6{seen[(n + 2) % N][27:0]}} ^ 168'(seed);
  end
  initial begin
    for (int t = 0; t < 200; t++) begin
      #1 clk = 1;
      #1 clk = 0;
      // Now and then nothing changes.
      if (t % 5 != 0) seed = {seed[30:0], seed[31] ^ seed[21] ^ seed[1] ^ seed[0]};
      #1;
      for (int n = 0; n < N; n++) hash = {hash[28:0], hash[31:29]} ^ seen[n] ^ 32'(^out[n]) ^ {24'd0, valid[n]};
    end
    $display("STARTLATCH %h %h %h %h", hash, seen[0], seen[N - 2], seen[N - 1]);
    $finish;
  end
endmodule
