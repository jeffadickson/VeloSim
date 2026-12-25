// `target <= #delay value;` in clocked blocks: the value and the place are taken now and stored after the delay. Several
// delays at once, none at all, delays longer than a cycle, variable ones, two stores to one variable, parts, arrays, tasks.
// Verilator 5.050 agrees on all but `longer` and `parts` (it overwrites values that still wait), `mem[8]`, which it stores into
// `mem[0]`, and `comb_q`, where it never finishes.
`timescale 1ns/1ps
interface link; logic [7:0] q; endinterface
module stage #(parameter TPD = 1) (input logic clk, rst, input logic [7:0] d, output logic [7:0] q);
  always_ff @(posedge clk or posedge rst) if (rst) q <= #TPD 0; else q <= #TPD d;
endmodule
module t;
  typedef struct packed { logic [3:0] a; logic [11:0] b; } pair_t;
  logic clk = 0, rst = 1;
  int n = 0;
  always #5 clk = ~clk;
  always_ff @(posedge clk) n <= n + 1;
  logic [7:0] plain, none, three, last, mix, longer, taken, task_q, neg_q, piped, varied, initial_q, comb_q;
  logic [2:0] at;
  logic [99:0] wide;
  pair_t pair;
  logic [31:0] mem [0:7];
  logic [89:0] wides [4];
  logic carry;
  logic [7:0] sum;
  logic [15:0] parts;
  real r = 0;
  string text = "";
  link l();
  stage #(2) s (.clk, .rst, .d(plain), .q(piped));
  always_ff @(posedge clk) if (rst) begin plain <= #1 0; none <= #0 1; three <= #3 2; at <= #1 0; end
    else begin plain <= #1 plain + 3; none <= #0 plain ^ none; three <= #3 three + plain; at <= #1 at + 1; end
  always_ff @(posedge clk) begin last <= #2 8'h11; if (n[0]) last <= #2 n[7:0]; end
  always_ff @(posedge clk) begin mix <= #7 8'hA0 | n[3:0]; mix <= #2 8'h50 | n[3:0]; mix <= 8'(n); end
  always_ff @(posedge clk) longer <= #23 n[7:0];
  always_ff @(posedge clk) begin mem[at] <= #1 n * 7; mem[at + 1][7:4] <= #1 n[3:0]; mem[at + 1][at] <= #2 n[1]; end
  always_ff @(posedge clk) begin wides[at[1:0]] <= #1 {3{n[29:0]}}; wides[at[1:0]][n[5:0] +: 8] <= #2 n[7:0]; end
  always_ff @(posedge clk) begin wide <= #1 {wide[89:0], n[9:0]}; wide[at * 8 +: 8] <= #1 8'hFF; end
  always_ff @(posedge clk) begin pair.a <= #1 n[3:0]; pair.b[at] <= #1 ~pair.b[at]; end
  always_ff @(posedge clk) {carry, sum} <= #1 9'(n * 5) + 9'(sum);
  always_ff @(posedge clk) begin r <= #1 r + 0.5; text <= #1 $sformatf("n%0d", n); text <= #4 $sformatf("later%0d", n); end
  always_ff @(posedge clk) l.q <= #1 n[7:0] ^ 8'h3C;
  always_ff @(negedge clk) neg_q <= #1.5 -8'(n);
  always @(posedge clk) varied <= #(n % 4) n[7:0];
  always @(posedge clk) for (int i = 0; i < 4; i++) parts[i * 4 +: 4] <= #1 4'(n + i);
  logic [7:0] now;
  always @(posedge clk) begin now = 8'(n); taken <= #1 now * 3; now = 0; end
  task automatic add(input logic [7:0] by); task_q <= #1 task_q + by; endtask
  always_ff @(posedge clk) if (rst) task_q <= 0; else add(8'(n));
  always @* comb_q <= #1 plain ^ 8'h55;
  initial begin
    {plain, none, three, last, mix, longer, taken, neg_q, piped, varied, comb_q, at, wide, pair, carry, sum, parts, l.q} = '0;
    foreach (mem[i]) mem[i] = i;
    foreach (wides[i]) wides[i] = 0;
    initial_q <= #4 1; initial_q <= #30 2; initial_q <= #30 3; initial_q <= 0;
    #21 rst = 0;
    initial_q <= #300 9;
  end
  logic [31:0] hash = 0;
  function automatic logic [31:0] mixed(input logic [31:0] h, input logic [31:0] v); return ({h[26:0], h[31:27]} ^ v) * 32'h01000193; endfunction
  initial begin
    #0.25;
    forever begin
      #1;
      hash = mixed(hash, {plain, none, three, last});
      hash = mixed(hash, {mix, longer, taken, task_q});
      hash = mixed(hash, {neg_q, piped, varied, initial_q});
      hash = mixed(hash, {pair, sum, l.q});
      hash = mixed(hash, wide[31:0] ^ wide[63:32] ^ wide[99:68]);
      foreach (mem[i]) hash = mixed(hash, mem[i]);
      foreach (wides[i]) hash = mixed(hash, wides[i][31:0] ^ wides[i][89:58]);
      hash = mixed(hash, {comb_q, 7'd0, carry, parts} ^ 32'(int'(r * 2)));
      hash = mixed(hash, text.len() + text[text.len() - 1]);
`ifdef SHOW
      $display("%0t %h %h %h %h | %h %h %h %h | %h %h %h %h | %h %h %h | %h | %p | %p | %h %h %h %0.1f %s", $time, plain, none, three, last, mix, longer, taken, task_q, neg_q, piped, varied, initial_q, pair, sum, l.q, wide, mem, wides, comb_q, carry, parts, r, text);
`endif
      if ($time > 3000) begin $display("LATE_STORES %h %h %h %s", hash, plain, task_q, text); $finish; end
    end
  end
endmodule
