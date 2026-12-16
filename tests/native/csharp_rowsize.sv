// An absent row reads as an empty dynamic array. Its predicate
// may be satisfied without growing the outer array.
class Sizes;
  rand int a[][];
  constraint dims { a.size()==1; a[1].size < 10; a[0].size==2; }
endclass
module t;
  Sizes s;
  initial begin
    s=new;
    if (!s.randomize()) $stop;
    if (s.a.size()!=1 || s.a[0].size()!=2) $stop;
    if (s.randomize() with { a[1].size()>0; }) $stop;
    if (s.a.size()!=1 || s.a[0].size()!=2) $stop;
    if (s.randomize() with { a[0].size()==3; }) $stop;
    $display("ROW_SIZE_OK");
    $finish;
  end
endmodule
