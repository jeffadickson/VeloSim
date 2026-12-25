// A 1,024 word array goes through four levels of ports, one word is read
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [31:0] m [0:1023]; logic [31:0] o; initial foreach (m[i]) m[i] = i;
  always_ff @(posedge clk) begin m[r[9:0]] <= r; s <= s ^ o; end
  l1 u(.m, .a(r[19:10]), .o);
endmodule
module l1(input logic [31:0] m [0:1023], input logic [9:0] a, output logic [31:0] o); l2 u(.*); endmodule
module l2(input logic [31:0] m [0:1023], input logic [9:0] a, output logic [31:0] o); l3 u(.*); endmodule
module l3(input logic [31:0] m [0:1023], input logic [9:0] a, output logic [31:0] o); assign o = m[a];
endmodule
