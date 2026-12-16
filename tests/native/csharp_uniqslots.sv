// VSIM-M10-QUAL-206. Exhaust a small domain on a sparse subset.
// Unselected elements can collide, and an impossible group cannot publish.
class Selected;
  rand bit [1:0] a[3:9];
  rand int b[5];
  constraint sparse_group {unique {a[9],a[4],a[6],a[3]};}
  constraint wide {unique {b[0],b[4]};}
endclass
class Impossible;
  rand bit a[3];
  constraint too_many {unique {a[0],a[1],a[2]};}
endclass
class Aliased;
  rand int b[5];
  constraint repeated {unique {b[3],b[3]};}
endclass
module t;
  Selected s;
  Impossible i;
  Aliased d;
  int seen, free_values;
  initial begin
    s=new;
    i=new;
    d=new;
    free_values=0;
    repeat(64) begin
      if(!s.randomize()) $stop;
      seen=(1<<s.a[9])|(1<<s.a[4])|(1<<s.a[6])|(1<<s.a[3]);
      if(seen!=15 || s.b[0]==s.b[4]) $stop;
      free_values=free_values|(1<<s.a[5]);
    end
    if(free_values!=15) $stop;
    i.a[1]=1;
    if(i.randomize() || i.a[1]!=1) $stop;
    d.b[3]=123;
    if(d.randomize() || d.b[3]!=123) $stop;
    $display("UNIQUE_ELEMENTS_OK");
    $finish;
  end
endmodule
