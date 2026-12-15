module t;
  real val;
  typedef enum logic [7:0] { Idle=7, Busy=13 } State;
  State state;
  logic signed [8:0] number;
  initial begin
    state=Busy;
    $display("state %p/%s/%0d", state, state, state);
    val=0.125;
    number=-3;
    $display("signed %p compact %0p real %p", number, number, val);
    $timeformat(-9, 2, "ns", 6);
    $timeformat(-9);
    $display("time %0t", 17);
    $finish;
  end
endmodule
