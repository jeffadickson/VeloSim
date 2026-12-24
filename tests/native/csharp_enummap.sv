// Static associative state is initialized before object construction.
// The second constructor must see the update from the first object.
class Labels;
  typedef enum int {Low=-3, High=9, Next} code_t;
  static string names[code_t]='{Low:"low",Next:"next",High:"high"};
  protected code_t state;
  function new();
    this.state=Low;
    if (names[this.state]!="low" || names[Next]!="next" || names.num()!=3) $stop;
  endfunction
  function string current();
    return names[High];
  endfunction
  function void change();
    names[High]="shared";
  endfunction
endclass
module t;
  initial begin
    automatic Labels a=new;
    automatic Labels b;
    if (a.current()!="high") $stop;
    a.change();
    b=new;
    if (b.current()!="shared" || a.current()!="shared") $stop;
    $display("ENUM_MAP_OK");
    $finish;
  end
endmodule
