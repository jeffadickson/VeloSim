// A task gets a queue of 256 words as input and reads its size
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [31:0] q [$];
  initial repeat (256) q.push_back(5);
  function automatic int len(input logic [31:0] x [$]); return x.size(); endfunction
  always @(posedge clk) begin q.push_back(r); void'(q.pop_front()); s <= s + len(q); end
endmodule
