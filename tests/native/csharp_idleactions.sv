// Clocked processes that are left out while nothing they read has changed, next to the actions of assertions,
// which store into the same registers or into what the processes read.
module cell_ #(parameter int N = 0) (input logic clk, input logic [15:0] d, output logic [15:0] q);
  logic [15:0] c = 0, e = 0;
  always_ff @(posedge clk) begin c <= d ^ 16'(N); e <= c; end
  assign q = c ^ e;
endmodule
module t;
  localparam int N = 24;
  logic clk = 0; always #5 clk = ~clk;
  logic slow = 0; always #35 slow = ~slow;
  logic [15:0] d [N], q [N], all; int cycle = 0;
  logic [15:0] held = 3, kept = 0, now = 0, seen = 0, copy = 0, wired;
  logic [63:0] sum = 0;
  logic [15:0] mem [4] = '{default: 0}; logic [1:0] at = 0;
  initial foreach (d[i]) d[i] = 0;
  for (genvar i = 0; i < N; i++) begin : u cell_ #(.N(i)) x(.clk, .d(d[i]), .q(q[i])); end
  always_comb begin all = 0; foreach (q[i]) all = {all[14:0], all[15]} ^ q[i]; end
  assign wired = now ^ 16'h5a5a;
  always @(posedge clk) kept <= held;             // The action stores into kept as well
  always @(posedge clk) mem[at] <= held;          // and into mem
  always @(posedge clk) seen <= now;              // Only the action stores into now, at once
  always @(posedge clk) copy <= wired + seen;
  always @(posedge clk) begin
    if (cycle % 60 == 30) at <= at + 1;
    if (cycle % 40 == 0) d[cycle / 40 % N] <= 16'(cycle * 7);
    if (cycle % 100 == 50) held <= held + 5;
  end
  a: assert property (@(negedge slow) cycle % 3 != 1) kept <= kept + 100; else ;
  b: assert property (@(negedge slow) cycle % 4 != 1) now = now + 1; else now = now ^ 16'h80;
  c: assert property (@(negedge slow) cycle % 5 != 1) mem[2] <= 7; else ;
  always @(posedge clk) begin
    cycle <= cycle + 1; sum = {sum[62:0], sum[63]} ^ 64'({kept, seen, copy, all}) ^ 64'(mem[2]) ^ 64'(mem[1]);
    if (cycle % 50 == 7) $display("%0d %0d %0d %h %h", cycle, kept, seen, copy, sum);
    if (cycle == 400) $finish;
  end
  always @(negedge clk) if (cycle % 90 == 3) $display("neg %0d %0d %0d", kept, now, mem[2]);
endmodule
