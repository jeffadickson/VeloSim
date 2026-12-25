// A function gets a 1,024 word array as input and reads one word
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [31:0] mem [0:1023];
  function automatic logic [31:0] pick(input logic [31:0] m [0:1023], input logic [9:0] a); return m[a]; endfunction
  initial foreach (mem[i]) mem[i] = i * 77;
  always_ff @(posedge clk) begin s <= s ^ pick(mem, r[9:0]); mem[r[19:10]] <= r; end
endmodule
