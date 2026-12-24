// VSIM-M10-QUAL-202. Interleave explicit and whole-object draws
// across one complete cycle while checking the sibling's lifetime.
package pkg;
  virtual class Base #(type T=int);
    T data;
  endclass
  class Draw #(type T=int) extends Base #(T);
    randc bit [1:0] index;
    rand bit [7:0] other;
    function int pick();
      return randomize(index);
    endfunction
    function int sibling();
      return randomize(other);
    endfunction
  endclass
endpackage
module t;
  import pkg::*;
  class Leaf extends Draw;
  endclass
  Leaf d;
  int used;
  int prior;
  initial begin
    d=new;
    d.data=-7;
    repeat (8) begin
      used=0;
      repeat (2) begin
        d.other=99;
        d.index.rand_mode(0);
        if (!d.pick() || d.other!=99 || d.index.rand_mode()!=0) $stop;
        used=used | (1<<d.index);
        prior=d.index;
        if (!d.sibling() || prior!=d.index) $stop;
        d.index.rand_mode(1);
        if (!d.randomize()) $stop;
        used=used | (1<<d.index);
      end
      if (used!=15 || d.data!=-7) $stop;
    end
    $display("TYPE_BASE_OK");
    $finish;
  end
endmodule
