// String methods on call results and array elements, and shortreal bits.
module t;
  class Item;
    int k;
    function new(int k); this.k = k; endfunction
    function string name(); return $sformatf("Item%0d", k); endfunction
    virtual function string label(int n); return "abcdef"; endfunction
  endclass
  function automatic string text(int n); return $sformatf("%0d", n); endfunction
  Item items[4];
  string s, fixed[2], queued[$];
  shortreal sr;
  real dr;
  logic [63:0] b;
  initial begin
    foreach (items[i]) items[i] = new(i * 11);
    if (items[2].name().len() != 6) $stop;
    if (items[2].name().toupper() != "ITEM22") $stop;
    s = items[2].name().substr(4, 5);
    if (s != "22") $stop;
    if (text(1234).atoi() != 1234) $stop;
    if (items[0].label(1).toupper().substr(1, 3) != "BCD") $stop;
    if (items[1].name().getc(0) != "I") $stop;
    fixed[1] = "hello";
    queued.push_back("xyz");
    if (fixed[0].len() != 0 || fixed[1].len() != 5 || queued[0].len() != 3) $stop;
    if (fixed[1].toupper() != "HELLO" || fixed[1] != "hello") $stop;
    sr = 1.5;
    b = $realtobits(sr);
    dr = $bitstoreal(b);
    if (b != 64'h3ff8_0000_0000_0000 || dr != 1.5) $stop;
    $display("TEXTCALLS_OK");
    $finish;
  end
endmodule
