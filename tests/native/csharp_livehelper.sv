// Selecting this default makes the invalid helper reachable. Emitting a
// simulator for it would silently accept the missing static member.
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
  initial $display("%0d", Wrapper#()::read());
endmodule
