// Two distinct enum types with the same encoding must get separate static maps.
typedef enum bit { A0, A1 } First;
typedef enum bit { B0, B1 } Second;
class Registry #(type Key);
  static int slots[Key];
  static function void save(Key k, int v);
    slots[k] = v;
  endfunction
  static function int read(Key k);
    return slots[k];
  endfunction
endclass
module t;
  initial begin
    typedef First Alias;
    Registry#(First)::save(A1, 42);
    Registry#(Second)::save(B1, 17);
    if (Registry#(Alias)::read(A1) != 42) $stop;
    if (Registry#(Second)::read(B1) != 17) $stop;
    $display("ENUMKEY_OK");
    $finish;
  end
endmodule
