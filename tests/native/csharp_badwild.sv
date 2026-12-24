// A wildcard map cannot provide a declared type for first()'s cursor.
class Bag;
  rand int map[*];
  function int cursor();
    int key;
    return map.first(key);
  endfunction
endclass
module t;
  Bag b;
  initial begin
    b=new;
    if (b.cursor()) $stop;
    $finish;
  end
endmodule
