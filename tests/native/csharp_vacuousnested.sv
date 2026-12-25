// Vacuous successes of properties with nested operators, next to plain ones, in a design that never switches actions.
module t;
  logic clk = 0, a = 0, b = 1;
  int pass[6], fail[6];
  always #5 clk = ~clk;
  default clocking @(posedge clk); endclocking
  p0: assert property (a |-> b) pass[0]++; else fail[0]++;
  p1: assert property (a |-> (b |=> (b and b))) pass[1]++; else fail[1]++;
  p2: assert property (nexttime (a |-> b)) pass[2]++; else fail[2]++;
  p3: assert property ((a |-> b) and (b |-> b)) pass[3]++; else fail[3]++;
  p4: assert property (not (a |-> not b)) pass[4]++; else fail[4]++;
  p5: assert property (a |-> not b);
  initial begin
    #102 for (int i = 0; i < 6; i++) $display("%0d: %0d %0d", i, pass[i], fail[i]);
    $finish;
  end
endmodule
