// A direct static call makes the default body executable even when an
// explicit alternative exists. The abstract construction must be rejected.
virtual class Abstract; endclass
class Entry; endclass
class Factory #(type T=Abstract);
  static function T create();
    T obj=new;
    return obj;
  endfunction
endclass
module t;
  Factory#(Entry) other;
  Abstract a;
  initial a=Factory#()::create();
endmodule
