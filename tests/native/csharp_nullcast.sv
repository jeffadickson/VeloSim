// A null literal is compatible with class handles even when the
// destination previously held an object. An integer zero is distinct.
class Parent;
  int value=81;
endclass
class Subclass extends Parent;
endclass
module t;
  Parent p;
  Subclass s;
  Subclass saved;
  int zero;
  initial begin
    s=new;
    saved=s;
    p=Parent'(s);
    if (p!=s || p.value!=81) $stop;
    p=Parent'(null);
    if (p!=null) $stop;
    if ($cast(s,zero)!=0 || s!=saved) $stop;
    if ($cast(s,null)!=1 || s!=null) $stop;
    void'($cast(s,saved));
    if (s!=saved) $stop;
    void'($cast(s,zero));
    if (s!=saved) $stop;
    if (saved==null || saved.value!=81) $stop;
    $display("NULL_CAST_OK");
    $finish;
  end
endmodule
