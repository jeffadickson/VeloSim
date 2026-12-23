// VSIM-M10-QUAL-188. An ordinary instance call is not a draw.
class Item;
  int x;
  function void touch();
    x=42;
  endfunction
endclass
module t;
  initial begin
    Item a;
    a=null;
    a.touch();
    $display("UNREACHABLE");
    $finish;
  end
endmodule
