// A live queue of wide elements cannot use a signed 32-bit scan.
class Wide;
  longint q[$];
  rand int n;
  constraint c { n<10; foreach(q[i]) n>i; }
endclass
module t;
  Wide w;
  initial begin
    w=new;
    if (w.randomize()) $stop;
    $finish;
  end
endmodule
