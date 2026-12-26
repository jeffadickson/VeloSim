// A condition on a random bit, next to a cyclic variable that no constraint names.
class Mixed;
  rand bit mode;
  rand bit [3:0] data;
  randc bit [1:0] cycle;
  constraint pick { (mode==1'b0) -> data==4'h3; }
endclass
module t;
  Mixed i;
  int bad;
  bit [1:0] modes;
  bit [3:0] seen;
  initial begin
    i=new();
    repeat (20) begin
      seen = 0;
      repeat (4) begin
        if (i.randomize() != 1) bad |= 1;
        if (!i.mode && i.data != 3) bad |= 2;
        modes[i.mode] = 1;
        seen[i.cycle] = 1;
      end
      if (seen != 4'hf) bad |= 4;
    end
    if (modes != 3) bad |= 8;
    $display("bad %0h", bad); $finish;
  end
endmodule
