// Whole unpacked slices preserve declaration order, including when
// the parameter in the receiving module has the opposite direction.
module Receiver #(parameter int unsigned P[2]='{0,0})(output wire [31:0] code);
  assign code=P[0]*100+P[1];
endmodule
module t;
  localparam int unsigned down[7:3]='{1,2,3,4,5};
  localparam int unsigned up[3:7]='{6,7,8,9,10};
  localparam int unsigned a[1:0]=down[5+:2];
  localparam int unsigned b[2]=up[5-:2];
  localparam int unsigned c[2]=down[6:5];
  wire [31:0] x,y;
  Receiver #(.P(a)) r(x);
  Receiver #(.P(up[4+:2])) s(y);
  initial begin
    #1;
    if (a[1]!=2 || a[0]!=3 || b[0]!=7 || b[1]!=8) $stop;
    if (c[0]!=2 || c[1]!=3) $stop;
    if (x!=203 || y!=708) $stop;
    $display("PARAMSLICE_OK");
    $finish;
  end
endmodule
