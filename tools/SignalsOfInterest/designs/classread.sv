// A class object with an array of 256 words, one word is read through a method
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  class c; logic [31:0] m [0:255]; function new; foreach (m[i]) m[i] = i; endfunction function logic [31:0] get(int i); return m[i]; endfunction function void put(int i, logic [31:0] v); m[i] = v; endfunction endclass
  c o; initial o = new; always @(posedge clk) begin o.put(int'(r[7:0]), r); s <= s ^ o.get(int'(r[15:8])); end
endmodule
