// Query declaration order and label spelling on sparse enums.
class Catalog #(type E);
  static function string endpoints();
    E entry;
    return {entry.first().name(), "/", entry.last().name()};
  endfunction
endclass
module t;
  typedef enum int { Top=17, Middle=2, Bottom=9 } mark;
  typedef enum int { BeginMark=42, EndMark=12 } pair_t;
  mark item;
  int history[item.num];
  initial begin
    if (Catalog#(mark)::endpoints() != "Top/Bottom") $stop;
    if (Catalog#(pair_t)::endpoints() != "BeginMark/EndMark") $stop;
    if ($size(history)!=3 || item.first!=17 || item.last()!=9) $stop;
    $display("ENUMORDER_OK");
    $finish;
  end
endmodule
