// VSIM-M10-QUAL-210. A static constraint on a cyclic variable, switched off and on for all objects.
class Ring;
  randc bit [2:0] x;
  static constraint limited { x<3; }
endclass
module t;
  Ring r, other;
  int bad;
  bit [7:0] seen;
  initial begin
    r=new; other=new;
    repeat (3) begin
      if (r.randomize() != 1 || r.x > 2) bad |= 1;
      seen[r.x] = 1;
    end
    if (seen != 8'h07) bad |= 2;
    r.limited.constraint_mode(0);
    repeat (24) begin
      if (r.randomize() != 1 || other.randomize() != 1) bad |= 4;
      seen[r.x] = 1; seen[other.x] = 1;
    end
    if (seen != 8'hff) bad |= 8;
    other.limited.constraint_mode(1);
    repeat (6) if (r.randomize() != 1 || r.x > 2 || other.randomize() != 1 || other.x > 2) bad |= 16;
    $display("bad %0h", bad); $finish;
  end
endmodule
