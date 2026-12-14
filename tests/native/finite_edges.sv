module t;
  bit clk=0, falling=1;
  int eventCount, mirror;
  logic signed [23:0] signed24=1;
  int data=7, seen, count, falls, changes;
  always @(posedge clk) begin
    seen <= data;
    count <= count+1;
  end
  always @(negedge falling) falls <= falls+1;
  always @(edge clk) changes <= changes+1;
  always @(clk) begin
    eventCount++;
    mirror=eventCount;
  end
  initial begin
    #1;
    data <= 18;
    clk=1;
    falling=0;
    #1;
    if (seen!=7 || data!=18 || count!=1 || falls!=1 || changes!=1) $stop;
    clk=0;
    #1;
    clk <= 1;
    data <= 31;
    #1;
    if (seen!=31 || count!=2 || changes!=3) $stop;
    if (eventCount!=3 || mirror!=3) $stop;
    $display("decimal [%d] [%0d]",signed24,signed24);
    $display("edges %0d %0d %0d %0d",seen,count,falls,changes);
    $finish;
  end
endmodule
