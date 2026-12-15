// Class specializations use their own signed limit. State is read at each draw.
class Window #(int LIMIT=3);
  rand int value;
  int floor=-10;
  constraint cap { value<=LIMIT; }
endclass
module t;
  Window#() a;
  Window#(5) b;
  Window#(-2) c;
  int ok,i,old;
  initial begin
    a=new; b=new; c=new;
    for (i=-8; i<=6; ++i) begin
      b.floor=i;
      old=b.value;
      ok=b.randomize() with { value>floor; };
      if (ok!=(i<5)) $stop;
      if (ok && (b.value<=i || b.value>5)) $stop;
      if (!ok && b.value!=old) $stop;
      if (b.floor!=i) $stop;
    end
    a.floor=2;
    b.floor=4;
    c.floor=-3;
    repeat(32) begin
      ok=a.randomize() with { value>floor; };
      if (!ok || a.value!=3) $stop;
      ok=b.randomize() with { value>floor; };
      if (!ok || b.value!=5) $stop;
      ok=c.randomize() with { value>floor; };
      if (!ok || c.value!=-2) $stop;
    end
    b.value.rand_mode(0);
    b.floor=5;
    ok=b.randomize() with { value>floor; };
    if (ok || b.value!=5 || b.floor!=5) $stop;
    $display("state bounds checked");
    $finish;
  end
endmodule
