// Calls through an abstract handle must use the concrete implementation.
// The class-valued input depends on a forwarded type and zero-valued tag.
class Row #(type T, int ID = 0);
  T value;
endclass
virtual class Readable #(type T = int, int ID = 0);
  pure virtual function int read(Row#(T,ID) item);
endclass
class Reader extends Readable#(int,0);
  function int read(Row#(int,0) item);
    return item.value + 5;
  endfunction
endclass
module t;
  Reader impl;
  Readable#(int,0) base_handle;
  Row#(int) payload;
  initial begin
    impl = new;
    payload = new;
    payload.value = 37;
    base_handle = impl;
    if (base_handle.read(payload) != 42) $fatal(1,"dispatch");
    $display("PURE_DISPATCH_OK");
    $finish;
  end
endmodule
