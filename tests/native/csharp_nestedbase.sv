// Nested names hide one another. A qualified base must retain its own
// members and virtual slot, while the child sees the outer data type.
class Outer;
  virtual class Node;
    int bias = 3;
    virtual function int read();
      return bias;
    endfunction
  endclass
endclass
class Layer #(type T = string) extends Outer;
  class Node extends Outer::Node;
    T payload;
    function int read();
      return bias + 4;
    endfunction
  endclass
endclass
module t;
  Outer::Node base_handle;
  Layer#(int)::Node a;
  Layer#()::Node b;
  initial begin
    a = new;
    b = new;
    a.payload = 17;
    b.payload = "typed";
    base_handle = a;
    if (base_handle.read() != 7 || a.payload != 17) $fatal(1,"base");
    b.bias = 9;
    base_handle = b;
    if (base_handle.read() != 13 || b.payload != "typed") $fatal(1,"child");
    if (a.read() != 7) $fatal(1,"shared storage");
    $display("NESTED_BASE_OK");
    $finish;
  end
endmodule
