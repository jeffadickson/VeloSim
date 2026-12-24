// Widths below 64 can have the same C++ storage type. Validate before
// emission, including inherited prototypes through an abstract base.
virtual class Port;
  pure virtual function int read(bit [7:0] data);
endclass
virtual class Mid extends Port;
endclass
class Bad extends Mid;
  function int read(bit [6:0] data);
    return data;
  endfunction
endclass
module t;
  Bad obj;
endmodule
