module t;
  real val;
  real samples[2];
  typedef enum logic [7:0] { Idle=7, Busy=13 } State;
  State state;
  logic signed [8:0] number;
  initial begin
    state=Busy;
    if ($cast(state, 8'd10)) $stop;
    if (state != Busy) $stop;
    if (!$cast(state, 8'd7)) $stop;
    if (state != Idle) $stop;
    $cast(state, 8'd13);
    $display("%04d %08x", -3, 32'h123);
    $display("extra", 8'd4);
    $display("state %p/%s/%0d", state, state, state);
    samples[0] = -2;
    samples[1] = 1.25;
    if (samples[0] + samples[1] != -0.75) $stop;
    if ($sformatf("%p", samples[1]) != "1.25") $stop;
    $display("real elements %p %p %p", samples[0], samples[1], samples[2]);
    if ($sscanf("3.5", "%f", samples[0]) != 1) $stop;
    if (samples[0] != 3.5) $stop;
    val=0.125;
    number=-3;
    $display("signed %p compact %0p real %p", number, number, val);
    $timeformat(-9, 2, "ns", 6);
    $timeformat(-9);
    $display("time %0t", 17);
    $finish;
  end
endmodule
