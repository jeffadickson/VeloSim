// Two bits per instance. Distribute a slice in declaration order
// across a pair of indexed output slices with opposite range directions.
module Pair(input bit [1:0] a, output wire [1:0] y);
  assign y={a[0],a[1]};
endmodule
module t;
  bit [12:1] bus;
  wire [9:4] hi;
  wire [3:8] lo;
  Pair words[3:0](bus[10:3], {hi[5+:4],lo[7-:4]});
  initial begin
    bus='0;
    bus[10:3]=8'b10_11_00_01;
    #1;
    if (hi[8:5] !== 4'b01_11 || lo[4:7] !== 4'b00_10) $stop;
    if (words[2].a !== 3 || words[0].a !== 1) $stop;
    bus[10:3]=8'b01_10_11_00;
    #1;
    if ({hi[8:5],lo[4:7]} !== 8'b10_01_11_00) $stop;
    $display("INSTANCEPARTS_OK");
    $finish;
  end
endmodule
