module t;
interface class Readable; pure virtual function int read(); endclass
interface class A extends Readable; endclass
interface class B extends Readable; endclass
interface class D extends A,B; endclass
class Storage implements D;
  int state;
  virtual function int read(); return state; endfunction
endclass
Storage obj; D forked; A left; B right; Readable l,r;
initial begin
  obj=new; forked=obj; left=forked; right=forked; l=left; r=right;
  for (int k=0; k<256; k++) begin
    obj.state=k;
    if (l.read()!=k || r.read()!=k) $stop;
  end
  $display("shared %0d %0d", l.read(),r.read());
  $finish;
end
endmodule
