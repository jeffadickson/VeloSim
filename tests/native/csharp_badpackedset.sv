// VSIM-M10-QUAL-231. A wide bound beyond nonzero is unsupported.
// This must fail before publishing a model.
typedef enum bit [15:0] { RED=3, GREEN=7, BLUE=11 } Color;
class Values;
  constraint colors { color inside {RED,BLUE}; }
  constraint points {
    pin == 17;
    code inside {1,4} || code inside {4,8};
  }
  constraint range_c { mag > 2+3; mag < 4*3; payload > 2; }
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
    if (obj.randomize()) $stop;
    $finish;
  end
endmodule
