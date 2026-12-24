// VSIM-M10-QUAL-189. Equal integer values do not establish enum identity.
typedef enum int {ONE=1,TWO=2} A;
typedef enum int {RED=1,BLUE=2} B;
class Packet;
  rand A x;
endclass
module t;
  initial begin
    automatic Packet p=new;
    if (p.randomize() with {x==RED;}) $stop;
    $finish;
  end
endmodule
