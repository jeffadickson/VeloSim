// VSIM-M10-QUAL-231. Check the actual high limbs, sparse support,
// mask intersection, frozen values and atomic failure independently.
typedef enum bit [15:0] { RED=3, GREEN=7, BLUE=11 } Color;
class Values;
  constraint colors { color inside {RED,BLUE}; }
  constraint points {
    pin == 17;
    code inside {1,4} || code inside {4,8};
  }
  constraint range_c { mag > 2+3; mag < 4*3; payload > 0; }
  constraint one { |flags == 1'b1; flags[31:1] == 31'b0; }
  rand Color color;
  rand logic [63:0] pin;
  rand logic [47:0] code;
  rand logic [16:0] mag;
  rand logic [31:0] flags;
  rand logic [130:0] payload;
endclass
module t;
  Values obj;
  int covered;
  bit [130:0] seen;
  bit [130:0] all_set;
  initial begin
    obj=new;
    obj.srandom(358001);
    all_set='1;
    repeat (512) begin
      if (!obj.randomize()) $stop;
      if (obj.pin!=17 || obj.flags!=1) $stop;
      if (obj.mag<6 || obj.mag>11) $stop;
      if (obj.payload==0) $stop;
      if (obj.color==RED) covered|=1;
      else if (obj.color==BLUE) covered|=2;
      else $stop;
      case (obj.code)
        1: covered|=4;
        4: covered|=8;
        8: covered|=16;
        default: $stop;
      endcase
      seen=seen|obj.payload;
      all_set=all_set&obj.payload;
    end
    if (covered!=31 || seen!=131'h7ffffffffffffffffffffffffffffffff || all_set!=0) $stop;
    obj.payload.rand_mode(0);
    obj.payload=0;
    obj.pin=9;
    if (obj.randomize()) $stop;
    if (obj.pin!=9 || obj.payload!=0) $stop;
    obj.payload=131'h400000000000000000000000000000000;
    if (!obj.randomize()) $stop;
    if (obj.payload!=131'h400000000000000000000000000000000) $stop;
    $display("PACKED_OK");
    $finish;
  end
endmodule
