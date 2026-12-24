// VSIM-M10-QUAL-201. Mutual dependencies require a different solver.
class Cycle;
  rand int a,b;
  function int project(input int v); return v; endfunction
  constraint cyclic { a==project(b); b==project(a); }
endclass
module t;
  Cycle c;
  initial begin
    c=new;
    if (!c.randomize()) $stop;
  end
endmodule
