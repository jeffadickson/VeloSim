// No square equals 3 modulo 4. A bounded sampler does not prove it.
class Hard;
  rand bit [31:0] x;
  constraint impossible { x**2==3; }
endclass
module t;
  Hard obj;
  initial begin
    obj=new();
    if (!obj.randomize()) $display("FALSE_UNSAT");
    $finish;
  end
endmodule
