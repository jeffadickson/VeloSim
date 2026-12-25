// Conditions that parameters decide. The operands that can't matter close no loop.
module fifo #(parameter bit PASS = 1, parameter int W = 8, parameter bit ZERO = 0) (input logic clk, input logic wvalid, input logic [W-1:0] wdata, output logic rvalid, output logic [W-1:0] rdata);
  logic full = 0;
  logic [W-1:0] storage = 0, inner;
  assign rvalid = full || (PASS && wvalid);
  assign inner = (full || PASS == 1'b0) ? storage : wdata;
  assign rdata = (ZERO && !rvalid) ? W'(0) : inner;
  always_ff @(posedge clk) begin full <= wvalid; storage <= wdata; end
endmodule
module t;
  logic clk = 0;
  always #5 clk = ~clk;
  logic [15:0] x = 16'h1357;
  int n = 0;
  logic signed [6:0] low = -1; logic signed [7:0] one = 1; // of different widths, so their signs count
  logic v0, r0, v1, r1;
  logic [7:0] d0, q0, d1, q1;
  fifo #(.PASS(0)) a(clk, v0, d0, r0, q0);
  fifo #(.PASS(1), .ZERO(1)) b(clk, v1, d1, r1, q1);
  // What leaves the first queue decides what enters it. That is no loop, because nothing passes through it.
  assign v0 = x[0] | ~r0;
  assign d0 = {q0[6:0], r1} ^ x[7:0];
  assign v1 = r0 & x[1];
  assign d1 = q0 + 1;
  always @(posedge clk) begin
    x <= {x[14:0], x[15] ^ x[13] ^ x[12] ^ x[10]};
    n <= n + 1;
    $display("%b%b %h %h  %b%b %h %h", v0, r0, d0, q0, v1, r1, d1, q1);
    if (n == 40) begin $display("%b%b", (low + one) && 1'b1, 1'b0 || (low + one)); $display("DECIDED_OK"); $finish; end
  end
endmodule
