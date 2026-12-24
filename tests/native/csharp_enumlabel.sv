// Class label lookup follows the concrete base before enclosing scopes.
class Offset #(int N=1);
  typedef enum int { First=N, Next=N+1 } tag_t;
  function int get(); return Next; endfunction
endclass
package tags;
  class Base #(type T=int);
    typedef enum { First=17, Next=23 } tag_t;
  endclass
endpackage
module t;
  import tags::*;
  class Derived extends Base;
  endclass
  initial begin
    automatic Offset#(12) a = new;
    automatic Derived d = new;
    if (a.get()!=13 || a.First!=12) $stop;
    if (d.Next!=23 || Derived::First!=17) $stop;
    $display("ENUMLABEL_OK");
    $finish;
  end
endmodule
