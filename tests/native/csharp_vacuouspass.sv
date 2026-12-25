// An implication whose left side never matches holds, so the pass action runs (IEEE 1800-2023 16.14.1), and `not` of it
// fails. $assertvacuousoff stops only those pass actions. Cover directives count matches of the left side only.
// With all actions on, the simulator Verilator 5.050 gives the same counts for the assertions. It never runs the action of
// a cover directive, and $assertvacuousoff has no effect there on implications between plain Booleans.
module t;
  logic clk = 0, a = 0, b = 1, off = 0;
  int pass[17], fail[17], seen[3];
  always #5 clk = ~clk;
  default clocking @(posedge clk); endclocking
  p0: assert property (a |-> b) pass[0]++; else fail[0]++;
  p1: assert property (a |=> b) pass[1]++; else fail[1]++;
  p2: assert property (a |-> ##[1:3] b) pass[2]++; else fail[2]++;
  p3: assert property (b ##1 a |-> b) pass[3]++; else fail[3]++;        // The first attempt ends at the second tick.
  p4: assert property (b ##[1:2] a |-> b) pass[4]++; else fail[4]++;    // At the third tick
  p5: assert property (not (a |-> b)) pass[5]++; else fail[5]++;
  p6: assert property (disable iff (off) a |-> b) pass[6]++; else fail[6]++;
  p7: assume property (a |-> b) pass[7]++; else fail[7]++;
  p8: assert property (a |-> b until_with b) pass[8]++; else fail[8]++;
  p9: assert property (reject_on (off) a |-> b) pass[9]++; else fail[9]++;
  p14: assert property (accept_on (b) not (a |-> b)) pass[14]++; else fail[14]++;
  p15: assert property (reject_on (b) a |-> b) pass[15]++; else fail[15]++;       // The abort decides, whatever is inside.
  p16: assert property (sync_reject_on (b) b ##1 a |-> b) pass[16]++; else fail[16]++;
  p10: assert property (if (a) b) pass[10]++; else fail[10]++;
  p11: assert property (b |-> b) pass[11]++; else fail[11]++;
  p12: assert property (a #-# b) pass[12]++; else fail[12]++;           // Followed-by needs a match.
  p13: assert property (b |-> (a |-> b)) pass[13]++; else fail[13]++;
  c0: cover property (a |-> b) seen[0]++;
  c1: cover property (b |-> b) seen[1]++;
  c2: cover property (disable iff (off) a |-> ##1 b) seen[2]++;
  task show(string what);
    $write("%s:", what);
    foreach (pass[i]) $write(" %0d/%0d", pass[i], fail[i]);
    $display(" cover %0d %0d %0d", seen[0], seen[1], seen[2]);
    pass = '{default: 0}; fail = '{default: 0}; seen = '{default: 0};
  endtask
  initial begin
    #42 show("default");
    $assertvacuousoff; #40 show("vacuous off");
    $assertpasson; #40 show("pass on");
    $assertpassoff; #40 show("pass off");
    $assertnonvacuouson; #40 show("nonvacuous on");
    $assertpasson; off = 1; #40 show("disabled");
    off = 0; a = 1; #40 show("matched");
    $assertoff; #40 show("off");
    $finish;
  end
endmodule
