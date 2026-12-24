// Typed map indices use the expression's signedness before assignment.
class Casts #(type K);
  rand int data[K];
  constraint pins {
    data[8'shff] == 31;
    data[8'hff] == 47;
  }
  function new;
    data = '{-1:1, 255:2};
  endfunction
endclass
module t;
  initial begin
    automatic Casts#(bit[78:0]) x = new;
    if (x.data[8'shff] != 1 || x.data[8'hff] != 2) $stop;
    if (!x.randomize()) $stop;
    if (x.data[79'h7fffffffffffffffffff] != 31 || x.data[255] != 47) $stop;
    $display("KEYCASTS_OK");
    $finish;
  end
endmodule
