// VSIM-M10-QUAL-212. Unmodelled companion random fields must
// never be silently frozen or omitted from a guarded draw.
class G;
  rand bit select_pin, extra;
  rand int value;
  constraint guard { if (select_pin) { value==7; } }
endclass
module t;
  G obj;
  initial begin
    obj=new;
    if (!obj.randomize()) $stop;
    $finish;
  end
endmodule
