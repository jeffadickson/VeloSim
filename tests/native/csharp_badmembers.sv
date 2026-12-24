// Two union views overlap physically. Reject unsupported intersections.
typedef union packed { bit [7:0] a; bit [7:0] b; } byte_t;
class Overlap;
  rand byte_t word;
  constraint c { word.a==1; word.b==2; }
endclass
module t;
  Overlap c;
  initial begin
    c=new;
    if (c.randomize()) $stop;
    $finish;
  end
endmodule
