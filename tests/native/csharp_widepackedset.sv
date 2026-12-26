// VSIM-M10-QUAL-231. A bound beyond nonzero on a field over 128 bits.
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
  int bad;
  bit [130:0] seen;
  initial begin
    obj=new;
    obj.srandom(358001);
    repeat (40) begin
      if (obj.randomize() != 1) bad |= 1;
      if (obj.color != RED && obj.color != BLUE) bad |= 2;
      if (obj.pin != 17 || !(obj.code inside {1,4,8})) bad |= 4;
      if (obj.mag <= 5 || obj.mag >= 12 || obj.flags != 1) bad |= 8;
      if (obj.payload <= 2) bad |= 16;
      seen |= obj.payload;
    end
    if (seen[130:64] == 0 || seen[63:0] == 0) bad |= 32;
    $display("bad %0h", bad); $finish;
  end
endmodule
