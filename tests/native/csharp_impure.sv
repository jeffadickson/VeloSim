// A method with a write cannot be substituted by its return value.
class Source;
  rand int value;
  function int read();
    value=4;
    return value;
  endfunction
endclass
class Caller;
  Source s=new;
  int expected;
  function int run();
    return s.randomize() with { read()==local::expected; };
  endfunction
endclass
module t;
  Caller c=new;
  initial begin
    if (!c.run()) $stop;
    $finish;
  end
endmodule
