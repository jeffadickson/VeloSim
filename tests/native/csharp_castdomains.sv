// Distinct classes are incompatible even for a typed null. A failed
// conversion cannot clobber an existing handle or scalar destination.
class Base;
  int id=6;
endclass
class Child extends Base;
endclass
class Other;
endclass
module t;
  Base base;
  Child child;
  Other other;
  chandle opaque;
  int words[string];
  int sequence_q[$];
  real fraction;
  int x;
  bit signed [7:0] octet;
  bit [15:0] bits_in;
  int widened;
  string label;
  bit [95:0] letters;
  typedef enum int {Zero=0, High=513} code_t;
  code_t code;
  initial begin
    child=new;
    base=child;
    x=513;
    if ($cast(base,other)!=0 || base!=child) $stop;
    if ($cast(child,x)!=0 || child==null) $stop;
    if ($cast(opaque,x)!=0 || opaque!=null) $stop;
    fraction=3.5;
    words["x"]=47;
    sequence_q.push_back(3);
    if ($cast(fraction,words)!=0 || fraction!=3.5) $stop;
    if ($cast(fraction,sequence_q)!=0 || fraction!=3.5) $stop;
    code=type(code)'(x);
    if (code!=High) $stop;
    x=32'h41424344;
    label=type(label)'(x);
    if (label!="ABCD") $stop;
    x=-1;
    label=type(label)'(x);
    if (label.len()!=4) $stop;
    letters=96'h4142434445464748494a4b4c;
    label=type(label)'(letters);
    if (label!="ABCDEFGHIJKL") $stop;
    bits_in=16'h00ff;
    widened=type(octet)'(bits_in);
    if (widened!=-1) $stop;
    widened=type(octet)'(16'h00fe);
    if (widened!=-2) $stop;
    if ($cast(child,base)!=1 || child.id!=6) $stop;
    base=null;
    if ($cast(child,base)!=1 || child!=null) $stop;
    $display("CAST_DOMAINS_OK");
    $finish;
  end
endmodule
