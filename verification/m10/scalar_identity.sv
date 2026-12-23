class Base; endclass
typedef bit flag_t;
typedef int counter_t;
class Slot #(type T=Base);
  static int count;
  static function int step(); count=count+1; return count; endfunction
endclass
module t;
  initial begin
    if (Slot#(bit)::step()!=1) $stop;
    if (Slot#(flag_t)::step()!=2) $stop;
    if (Slot#(logic)::step()!=1) $stop;
    if (Slot#(bit signed)::step()!=1) $stop;
    if (Slot#(bit [0:0])::step()!=1) $stop;
    if (Slot#(int)::step()!=1) $stop;
    if (Slot#(counter_t)::step()!=2) $stop;
    if (Slot#(int unsigned)::step()!=1) $stop;
    if (Slot#(bit)::step()!=3) $stop;
    if (Slot#(int)::step()!=3) $stop;
    $display("scalar identity 10");
    $finish;
  end
endmodule
