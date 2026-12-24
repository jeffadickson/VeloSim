// A nested class inherits from an applied base. Bind the actual type
// in the enclosing class, and resolve inherited names before outer names.
class Parent #(type T);
  T data;
  int bias = 2;
  function int read();
    return bias;
  endfunction
endclass
class Box #(type T = int);
  class Child extends Parent#(T);
    T local_data;
    function int sum();
      return read() + bias;
    endfunction
  endclass
endclass
module t;
  Box#(bit [8:0])::Child obj;
  Parent#(bit [8:0]) view;
  initial begin
    obj = new;
    view = obj;
    obj.data = 9'h1f0;
    obj.local_data = 9'h1a2;
    if (view.data != 9'h1f0 || obj.local_data != 9'h1a2) $fatal(1,"type");
    if (obj.sum() != 4) $fatal(1,"inherited method");
    $display("APPLIED_BASE_OK");
    $finish;
  end
endmodule
