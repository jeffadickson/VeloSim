// VSIM-M10-QUAL-221. Two inherited contracts and a base constructor
// argument that depends on the derived constructor's input.
interface class Readable;
  pure virtual function int read();
endclass
interface class Writable extends Readable;
  pure virtual function void write(int x);
endclass
class Base;
  int value;
  function new(int n);
    value=n;
  endfunction
endclass
class Counter extends Base implements Writable;
  function new(int n);
    super.new(n+2);
  endfunction
  virtual function int read();
    return value;
  endfunction
  virtual function void write(shortint x);
    value=x;
  endfunction
endclass
module t;
  Counter obj;
  Writable w;
  Readable r;
  initial begin
    obj=new(5);
    w=obj;
    r=w;
    if (r.read()!=7) $stop;
    w.write(17);
    if (r.read()!=17 || obj.value!=17) $stop;
    $display("CONTRACT_OK");
    $finish;
  end
endmodule
