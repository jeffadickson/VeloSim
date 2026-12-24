// Strict order, frozen endpoints, diamond dependencies and rollback.
class Chain;
  rand int a, b, c, d;
  constraint edges { a < b; a < c; b < d; }
  constraint bounds { a > 1; d < 10; }
endclass
module t;
  Chain s;
  int ok;
  int a,b,c,d;
  initial begin
    s=new;
    s.a.rand_mode(0);
    s.d.rand_mode(0);
    for (a=1; a<=10; ++a)
      for (d=1; d<=10; ++d) begin
        s.a=a;
        s.d=d;
        s.b=33;
        s.c=44;
        ok=s.randomize() with { c < d; };
        if (ok!=(a>1 && d<10 && a+1<d)) $stop;
        if (s.a!=a || s.d!=d) $stop;
        if (ok && !(a<s.b && s.b<d && a<s.c && s.c<d)) $stop;
        if (!ok && (s.b!=33 || s.c!=44)) $stop;
      end
    s.rand_mode(1);
    repeat (32) begin
      ok=s.randomize() with { c < d; b < c; };
      if (!ok || !(1<s.a && s.a<s.b && s.b<s.c && s.c<s.d && s.d<10)) $stop;
      a=s.a;
      b=s.b;
      c=s.c;
      d=s.d;
      ok=s.randomize() with { d < a; };
      if (ok || s.a!=a || s.b!=b || s.c!=c || s.d!=d) $stop;
    end
    $display("order checked");
    $finish;
  end
endmodule
