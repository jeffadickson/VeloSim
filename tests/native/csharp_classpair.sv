// Ordered, named and forwarded pairs must be identical when the actual
// types match. The two owners deliberately use the same method name.
class Inc;
  static function int get(int x);
    return x + 1;
  endfunction
endclass
class Value;
  static function int get();
    return 41;
  endfunction
endclass
class Pair #(type Left, type Right);
  static function int combine();
    return Left::get(Right::get());
  endfunction
endclass
class Relay #(type T = Value) extends Pair#(Inc,T);
endclass
module t;
  Pair#(Inc,Value) p;
  Relay r;
  initial begin
    r = new;
    p = r;
    if (p == null || Pair#(.Right(Value),.Left(Inc))::combine() != 42) $fatal(1,"type pair");
    $display("CLASS_PAIR_OK");
    $finish;
  end
endmodule
