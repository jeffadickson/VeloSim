// Recheck both keys after every solve. Keys differ only above bit 63.
class Table #(type K);
  rand int data[K];
  constraint entries {
    data[1] == 17;
    data[65'h10000000000000001] == 23;
  }
  function new;
    data[1] = 3;
    data[65'h10000000000000001] = 5;
  endfunction
  function void verify;
    if (data.size() != 2) $stop;
    if (data[1] != 17 || data[65'h10000000000000001] != 23) $stop;
  endfunction
endclass
module t;
  initial begin
    automatic Table#(bit [78:0]) a = new;
    automatic Table#(logic [64:0]) b = new;
    repeat (2) begin
      if (!a.randomize() || !b.randomize()) $stop;
      a.verify();
      b.verify();
    end
    $display("KEYPARAM_OK");
    $finish;
  end
endmodule
