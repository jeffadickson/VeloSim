// Identical leaf names in two packages must select distinct functions
// and storage. A nested class also sees its enclosing static state.
package first;
  class Counters;
    static int n=3;
    static function int step(); n=n+1; return n; endfunction
  endclass
endpackage
package second;
  class Counters;
    static int n=40;
    static function int step(); n=n+2; return n; endfunction
  endclass
endpackage
class Shelf;
  static int hits=8;
  class Counters;
    static function int step(); hits=hits+3; return hits; endfunction
  endclass
endclass
module t;
  initial begin
    if (first::Counters::step()!=4) $stop;
    if (second::Counters::step()!=42) $stop;
    if (Shelf::Counters::step()!=11) $stop;
    if (Shelf::hits!=11 || first::Counters::n!=4 || second::Counters::n!=42) $stop;
    $display("QUALIFIED_STATIC_OK");
    $finish;
  end
endmodule
