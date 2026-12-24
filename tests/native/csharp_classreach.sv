// Elaborating a default body creates an internal helper specialization.
// It must not make the default executable unless a reachable use selects it.
class Source;
  static int x = 37;
endclass
class Lookup #(type T);
  static function int read();
    return T::x;
  endfunction
endclass
class Wrapper #(type S = int);
  typedef Lookup#(S) helper;
  static function int read();
    return helper::read();
  endfunction
endclass
module t;
  initial begin
    if (Wrapper#(Source)::read() != 37) $fatal(1,"wrong owner");
    $display("CLASS_REACH_OK");
    $finish;
  end
endmodule
