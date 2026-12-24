// Forward a required type through specialization, inheritance and a static call.
class Leaf #(type T);
  static function int tag(); return 23; endfunction
endclass
class Base #(type T);
  T value;
endclass
class Adapter #(type T) extends Base#(T);
  static function int read_tag(); return T::tag(); endfunction
endclass
module t;
  initial begin
    typedef Adapter#(Leaf#(int)) Wrapped;
    Wrapped a;
    a = new;
    a.value = new;
    if (Wrapped::read_tag() != 23 || a.value.tag() != 23) $stop;
    $display("FORWARDTYPE_OK");
    $finish;
  end
endmodule
