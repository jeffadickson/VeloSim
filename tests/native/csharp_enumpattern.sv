// A literal carries a label only in its own enum domain. A field in
// a pattern prints as a bit pattern, including a wide base type.
module t;
  typedef enum bit [3:0] { Orange=12, Lime=1 } Fruit;
  typedef enum bit [3:0] { Lilac=12, Rose=1 } Flower;
  typedef struct { Fruit fruit; Flower flower; } Pair;
  class Basket;
    typedef enum logic [95:0] { Tall=96'h2, Small=96'h1 } Height;
    Height h;
  endclass
  Pair p;
  Basket b;
  initial begin
    string text;
    p.fruit=Orange;
    p.flower=Rose;
    text=$sformatf("%p:%p:%0d", Orange,Lilac,Orange);
    if (text!="Orange:Lilac:12") $stop;
    if ($sformatf("%p",p)!="'{fruit:'hc, flower:'h1}") $stop;
    b=new;
    b.h=b.Tall;
    if ($sformatf("%p",b)!="'{h:'h2}") $stop;
    $display("ENUMPATTERN_OK");
    $finish;
  end
endmodule
