// A size with no upper bound. The solver has to find a solution without a huge allocation.
class Unbounded;
  rand int floor;
  rand int q[$];
  constraint c { floor > 0; q.size() >= floor; }
endclass
module t;
  int bad;
  initial begin
    automatic Unbounded p=new;
    repeat (20) begin
      if (p.randomize() != 1) bad |= 1;
      if (p.floor <= 0 || p.q.size() < p.floor) bad |= 2;
    end
    $display("bad %0h", bad); $finish;
  end
endmodule
