// VSIM-M10-QUAL-221. Every unguarded predecessor chain crosses
// the low bound. Frozen array failure must also preserve the scalar.
parameter int LIMIT = 19;
class Child;
  rand int code;
  rand int data[5];
  rand bit [3:0] lane[4];
  constraint c {
    code>=LIMIT;
    code<=LIMIT;
    foreach(data[k]) data[k]==data[k-2];
    foreach(lane[j]) lane[j]==lane[j-1];
  }
endclass
class Parent;
  rand Child child;
endclass
module t;
  Parent p;
  initial begin
    p=new;
    p.child=new;
    p.child.data[0]=7;
    p.child.lane[3]=8;
    p.child.code=99;
    p.child.data.rand_mode(0);
    if (p.randomize()) $stop;
    if (p.child.code!=99 || p.child.data[0]!=7 || p.child.lane[3]!=8) $stop;
    p.child.data.rand_mode(1);
    if (!p.randomize() || p.child.code!=19) $stop;
    for (int k=0;k<5;++k) if (p.child.data[k]!=0) $stop;
    for (int k=0;k<4;++k) if (p.child.lane[k]!=0) $stop;
    $display("PREVIOUS_OK");
    $finish;
  end
endmodule
