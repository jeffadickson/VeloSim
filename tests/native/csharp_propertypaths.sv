// Named properties, sequences and lets that read selected parts of variables in instances that are elaborated later.
module source(input logic [15:0] x);
  typedef struct packed {logic [3:0] high; logic [3:0] low;} pair_t;
  pair_t [1:0] b;
  logic [3:0] grid[2][2];
  assign b = x;
  always_comb foreach (grid[i, j]) grid[i][j] = x[4 * (2 * i + j) +: 4];
endmodule

module checker_(input logic clk, input logic [15:0] x);
  source u(x);
  property fixed; @(posedge clk) 1 |=> csharp_propertypaths.dut.u.b[0].low == 5; endproperty
  property given(index, expected); @(posedge clk) 1 |=> csharp_propertypaths.dut.u.b[index].high == expected; endproperty
  property inner(value, expected); @(posedge clk) 1 |-> value == expected; endproperty
  property outer(index); inner(csharp_propertypaths.dut.u.b[index].low, 4'd2); endproperty
  sequence seen(row, column); csharp_propertypaths.last.grid[row][column] == 4'd3; endsequence
  let part(index) = csharp_propertypaths.last.b[index].low;
  assert property (fixed) else $display("%0t fixed", $time);
  assert property (given(1, 4'd3)) else $display("%0t given 1", $time);
  assert property (given(0, 4'd3)) else $display("%0t given 0", $time);
  assert property (outer(1)) else $display("%0t outer 1", $time);
  assert property (outer(0)) else $display("%0t outer 0", $time);
  assert property (@(posedge clk) seen(0, 1)) else $display("%0t seen 0 1", $time);
  assert property (@(posedge clk) seen(1, 1)) else $display("%0t seen 1 1", $time);
  assert property (@(posedge clk) part(1) == 4'd4) else $display("%0t part 1", $time);
  assert property (@(posedge clk) part(0) == 4'd4) else $display("%0t part 0", $time);
endmodule

module csharp_propertypaths;
  bit clk = 0;
  logic [15:0] x = 16'h3215;
  checker_ dut(clk, x);
  source last(x + 16'h0220);
  always #5 clk = ~clk;
  always @(negedge clk) x = {x[11:0], x[15:12]};
  initial #42 $finish;
endmodule
