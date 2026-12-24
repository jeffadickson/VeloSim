// No finite upper bound. Do not invent a maximum allocation.
class Unbounded;
  rand int floor;
  rand int q[$];
  constraint c { floor > 0; q.size() >= floor; }
endclass
module t;
  initial begin
    automatic Unbounded p=new;
    if (p.randomize()) $stop;
    $finish;
  end
endmodule
