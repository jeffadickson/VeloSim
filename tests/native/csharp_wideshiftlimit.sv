// A shift count limits a field over 64 bits.
class Field;
  rand bit [64:0] data;
  int unsigned width;
  constraint limit { if (64 > width) data < (64'd1 << width); }
endclass
module t;
  Field f;
  int bad;
  initial begin
    f=new;
    for (int w = 0; w < 80; w++) begin
      f.width = w;
      if (f.randomize() != 1) begin
        bad |= 1;
      end else if (w < 64 && f.data >= (65'd1 << w)) bad |= 2;
    end
    $display("bad %0h", bad); $finish;
  end
endmodule
