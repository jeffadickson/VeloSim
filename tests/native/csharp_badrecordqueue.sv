// A concatenation is a single expression, not a positional struct literal.
typedef struct {string first,last;} names;
class C;
  names q[$];
endclass
module t;
  C obj;
  initial begin
    obj=new;
    obj.q.push_back({"a","b"});
    $finish;
  end
endmodule
