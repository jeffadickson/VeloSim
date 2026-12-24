// Driver delays on array elements, and declaration delays on an array net
// that is driven through a concatenation.
module t;
  logic [3:0] val[3];
  wire [3:0] #5 net[2];
  wire [3:0] #1 a;
  wire [3:0] b;
  int changes = 0;
  assign {net[0], net[1]} = {val[1], 4'hf - val[1]};
  assign #4 val[1] = val[0];
  assign #6 val[2] = val[0];
  assign #2 {a, b} = {val[0], ~val[0]};
  always @val changes <= changes + 1;
  always #50 val[0] <= val[0];
  initial begin
    val[0] = 0;
    #20 val[0] = 9;
    #1 if (b != 15) $stop;
    #1 #0 if (b != 6 || a != 0) $stop;
    #1 #0 if (a != 9) $stop;
    if (val[1] != 0) $stop;
    #1 #0 if (val[1] != 9 || val[2] != 0) $stop;
    #2 #0 if (val[2] != 9 || net[0] != 0 || net[1] != 15) $stop;
    #3 #0 if (net[0] != 9 || net[1] != 6) $stop;
    // A pulse shorter than the delay never arrives.
    val[0] = 1;
    #3 val[0] = 9;
    #20 if (val[1] != 9 || val[2] != 9 || net[0] != 9) $stop;
    // Time zero, three arrivals of 9, and both edges of the short pulse.
    if (changes != 6) begin $display("changes %0d", changes); $stop; end
    $display("ARRAY_DELAY_OK");
    $finish;
  end
endmodule
