// The template assumes its actual is constructible and has a value.
// Only the concrete specialization is requested by this design.
virtual class Abstract; endclass
class Entry;
  int value;
endclass
class Factory #(type T=Abstract);
  static function T create();
    T x=new;
    x.value=19;
    return x;
  endfunction
endclass
class Box #(type U=int);
  U element;
  function new();
    element=new;
  endfunction
endclass
typedef Factory#(Entry) Make;
module t;
  initial begin
    automatic Entry e=Make::create();
    automatic Box#(Entry) b=new;
    if (e==null || e.value!=19) $stop;
    if (b.element==null) $stop;
    b.element.value=7;
    if (e.value!=19 || b.element.value!=7) $stop;
    $display("CONCRETE_CLASSES_OK");
    $finish;
  end
endmodule
