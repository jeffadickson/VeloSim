// The static factory returns the same specialization as its lexical owner.
// Both instances must survive serialization with different layouts.
module t;
  class Word #(logic [7:0] W = 8'd3);
    bit [W-1:0] payload;
    static function Word#(W) make();
      Word#(W) result = new();
      return result;
    endfunction
    function int width();
      return W;
    endfunction
  endclass
  initial begin
    static Word#(8'd6) a = Word#(.W(6))::make();
    static Word#(3) b = Word#()::make();
    if (a == null || b == null) $fatal(1, "factory");
    if (a.width() != 6 || b.width() != 3) $fatal(1, "formal");
    a.payload = '1;
    b.payload = '1;
    if (a.payload != 63 || b.payload != 7) $fatal(1, "layout");
    $display("SCOPED_FACTORY_OK");
    $finish;
  end
endmodule
