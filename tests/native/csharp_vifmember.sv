// A virtual interface or chandle reached through a class handle.
interface bus; logic [7:0] data; endinterface
module t;
  class Holder; virtual bus b; endclass
  class Handle; chandle h; function new(chandle o); h = o; endfunction endclass
  class Source;
    static function Source get(); Source s = new; return s; endfunction
    function chandle pointer(); return null; endfunction
  endclass
  bus b0();
  Holder c;
  Handle p;
  initial begin
    c = new;
    if (c.b) $stop;
    c.b = b0;
    if (!c.b || c.b == null) $stop;
    c.b.data = 8'h5a;
    if (b0.data != 8'h5a) $stop;
    p = new(Source::get().pointer());
    if (p.h != null) $stop;
    $display("VIFMEMBER_OK");
    $finish;
  end
endmodule
