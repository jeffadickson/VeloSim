// The declaration scope owns the default. The caller's shadowing alias
// selects a different associative key and a separate static counter.
typedef bit [7:0] Key;
class Store #(type K = Key);
  static int count = 0;
  int entries[K];
endclass
module t;
  typedef bit [15:0] Key;
  Store#() a;
  Store#(bit [7:0]) b;
  Store#(Key) c;
  initial begin
    a = new;
    b = a;
    c = new;
    a.count = 9;
    a.entries[8'h42] = 12;
    c.entries[16'h0042] = 11;
    c.entries[16'h0142] = 27;
    if (b.count != 9 || c.count != 0) $fatal(1,"class identity");
    if (b.entries[8'h42] != 12 || c.entries.size() != 2) $fatal(1,"key");
    if (c.entries[16'h0042] != 11 || c.entries[16'h0142] != 27) $fatal(1,"alias");
    $display("ALIAS_KEY_OK");
    $finish;
  end
endmodule
