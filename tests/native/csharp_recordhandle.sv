// Members of an object reached through a class handle stored in an unpacked
// struct, read and written in place.
class Inner; int v = 3; string s = "in"; endclass
class C; int value; string name; real r; Inner in; typedef struct {string t; int n;} R; R rec; function new(int v); value=v; in=new; endfunction
 function int twice(); return value*2; endfunction endclass
module t;
  typedef struct { string tag; C obj; } S;
  S s; S a[2]; C o;
  initial begin
    o = new(42); s.obj = o; s.tag="x"; a[1].obj = o;
    if (s.obj.value !== 42) $stop;
    s.obj.value = 7; if (o.value !== 7) $stop;
    s.obj.name = "hi"; if (o.name != "hi" || s.obj.name != "hi") $stop;
    s.obj.r = 1.5; if (o.r != 1.5) $stop;
    if (s.obj.in.v !== 3 || s.obj.in.s != "in") $stop;
    s.obj.in.v += 2; if (o.in.v !== 5) $stop;
    s.obj.rec.t = "q"; s.obj.rec.n = 9; if (o.rec.t != "q" || o.rec.n !== 9) $stop;
    if (a[1].obj.value !== 7) $stop;
    if (s.obj.twice() !== 14) $stop;
    $display("RECORD_HANDLE_OK");
    $finish;
  end
endmodule
