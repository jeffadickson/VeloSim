// VSIM-M10-QUAL-196. Check static owner identity and side effects,
// plus implicit draws in a constructor and an ordinary instance method.
module t;
  class First;
    static int value;
    static function void clear(); value=0; endfunction
    static function int getv(); return value; endfunction
  endclass
  class Second;
    static int value;
    static function int getv(); return value; endfunction
  endclass
  class Item;
    rand int x;
    constraint fixed_x { x==42; }
    function new();
      if (randomize()!=1 || x!=42) $stop;
    endfunction
    function int check_frozen();
      x=6;
      x.rand_mode(0);
      if (randomize()!=0 || x!=6) $stop;
      return x;
    endfunction
  endclass
  initial begin
    automatic Item obj=new;
    First::value=11;
    Second::value=27;
    if (First::getv()!=11 || Second::getv()!=27) $stop;
    First::clear();
    if (First::getv()!=0 || Second::getv()!=27) $stop;
    if (obj.check_frozen()!=6) $stop;
    $display("METHODS_OK");
    $finish;
  end
endmodule
