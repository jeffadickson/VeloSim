interface Bus;
  int data;
endinterface
package Access;
  typedef virtual Bus Link;
  function automatic void put(input Link dst, input int n);
    dst.data=n;
  endfunction
  function automatic int get(input Link src);
    return src.data;
  endfunction
endpackage
module t;
  import Access::*;
  Bus bank[1:2]();
  initial begin
    put(bank[1],13);
    put(bank[2],19);
    put(bank[1],get(bank[1])+4);
    if (bank[1].data!=17 || bank[2].data!=19) $stop;
    if (get(bank[1])!=17 || get(bank[2])!=19) $stop;
    $display("banks %0d %0d",bank[1].data,bank[2].data);
    $finish;
  end
endmodule
