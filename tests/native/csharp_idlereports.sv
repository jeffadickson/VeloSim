// Clocked processes that only report, as checkers do. Each is left out after it was silent until something that it
// reads changes. While its condition holds it reports at every edge, and the texts keep their order.
module checker_ #(parameter int N = 0) (input logic clk, input logic [15:0] d);
  logic [15:0] last = 0;
  always_ff @(posedge clk) last <= d;
  always @(posedge clk) begin
    if (d[3:0] == 4'(N) && d[4]) $display("a%0d %0t %h", N, $time, d);
    if (last != d && (d[5] || last[5])) begin $write("b%0d ", N); $display("%0d", last ^ d); end
  end
  always @(posedge clk) if (d[7:0] == 8'(N * 5) && N != 0) $fwrite(1, "c%0d %h\n", N, last);
endmodule
module t;
  localparam int N = 12;
  logic clk = 0; always #5 clk = ~clk;
  logic slow = 0; always #20 slow = ~slow;
  logic [15:0] d [N]; int cycle = 0; int other = 0; logic quiet = 0;
  logic [7:0] mem [4] = '{default: 0};
  initial foreach (d[i]) d[i] = 0;
  for (genvar i = 0; i < N; i++) begin : u checker_ #(.N(i)) x(.clk, .d(d[i])); end
  function automatic logic odd(input logic [15:0] v); odd = ^v; endfunction
  always @(posedge clk) begin
    cycle <= cycle + 1;
    if (cycle % 4 == 1) d[cycle / 4 % N] <= 16'(cycle * 11);
    if (cycle % 64 == 3) d[cycle / 64 % N] <= 16'(cycle / 64 % N * 5);
    if (cycle % 50 == 9) mem[cycle / 50 % 4] <= 8'(cycle);
    if (cycle == 400) $finish;
  end
  always @(posedge clk) if (cycle % 7 == 0) other <= other + 1;
  // The condition holds for long, and the text changes with something else.
  always @(posedge clk) if (d[2][6:4] == 3) $display("other %0d", other);
  // A condition on the time alone, one with a function, and one on a memory
  always @(posedge clk) if ($time > 1000 && $time < 1040) $display("time %0t", $time);
  always @(posedge clk) if ($time % 700 == 5 && !quiet) $display("each %0t", $time);
  always @(posedge clk) if (odd(d[4]) && d[4][9:7] == 5) $display("odd %h", d[4]);
  always @(posedge clk) if (mem[1] == 59 && cycle < 65) $display("mem %0d", mem[1]);
  // A count that the process keeps itself
  always @(posedge clk) begin automatic int seen; static int runs = 0; seen = runs; runs = runs + 1; if (seen % 90 == 89) $display("runs %0d", runs); end
  // Another clock, and an asynchronous start
  always @(posedge slow or posedge d[5][0]) if (d[5][2:0] == 1) $display("slow %0t %h", $time, d[5]);
  // Written at once by the other edge
  always @(negedge clk) quiet = cycle > 150 && cycle < 300;
  always @(posedge clk) if (quiet && d[7] % 5 == 3) $display("quiet %h", d[7]);
endmodule
