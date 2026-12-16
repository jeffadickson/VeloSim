// VSIM-M10-QUAL-217. Legal encodings are sparse, and the bounds
// remove a different endpoint in the derived class.
typedef enum bit [3:0] { A=0, B=2, C=9, D=15 } code_t;
class Base;
  rand code_t x[2];
  constraint bx {
    unique {x};
    x[0]>0; x[1]>0;
    x[0]<15; x[1]<15;
  }
endclass
class Pair extends Base;
  rand code_t y[2];
  constraint by {
    unique {y};
    {y[0]<9}; {y[1]<9};
  }
endclass
class Impossible;
  rand code_t z[3];
  constraint bz { unique {z}; z[0]<9; z[1]<9; z[2]<9; }
endclass
module t;
  Pair p;
  Impossible q;
  int a,b;
  initial begin
    p=new;
    p.srandom(318001);
    repeat (4096) begin
      if (!p.randomize()) $stop;
      if (p.x[0]==2 && p.x[1]==9) a++;
      else if (p.x[0]!=9 || p.x[1]!=2) $stop;
      if (p.y[0]==0 && p.y[1]==2) b++;
      else if (p.y[0]!=2 || p.y[1]!=0) $stop;
    end
    if (a<1750 || a>2350 || b<1750 || b>2350) $stop;
    q=new;
    q.z[0]=D;
    q.z[1]=B;
    q.z[2]=C;
    if (q.randomize()) $stop;
    if (q.z[0]!=15 || q.z[1]!=2 || q.z[2]!=9) $stop;
    $display("UNIQUE_ARRAY_OK");
    $finish;
  end
endmodule
