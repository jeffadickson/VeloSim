// Drive the same input pattern for the positive run and both mutations.
// Only tick two is a common endpoint. A disabled attempt cannot contribute.
module t;
  bit clk, start, done, guard;
  int matched, failed;
  sequence enabled;
    first_match(start intersect guard);
  endsequence
  assert property (@(posedge clk) disable iff (!guard)
    enabled |-> ((start ##[1:2] done) intersect (guard ##[2:3] done)))
    matched++; else failed++;
  initial begin
    if ((4'b0010 <-> 4'b1000) !== 1'b1 || (4'b0000 <-> 4'b1000) !== 1'b0) $stop;
    guard=1; start=1;
    #1 clk=1;
    #1 clk=0; start=0; done=1;
    #1 clk=1;
    #1 clk=0;
    #1 clk=1;
    #1 clk=0; done=0; start=1;
    #1 clk=1;
    #1 clk=0; guard=0;
    #1 clk=1;
    #1 clk=0; guard=1; start=0;
    #1 clk=1;
    #1 clk=0;
    // Three ticks without start pass vacuously.
    if (matched!=4 || failed!=0) $stop;
    $display("matched=%0d failed=%0d",matched,failed);
    $finish;
  end
endmodule
