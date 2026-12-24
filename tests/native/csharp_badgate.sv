// VSIM-M10-QUAL-224. Do not decide a live guard by reading stale state.
class Free;
  rand bit enabled;
  rand bit [7:0] x;
  constraint c { enabled -> x dist { 7:=1 }; }
endclass
module t;
  initial begin
    automatic Free f=new;
    if (f.randomize()) $stop;
    $finish;
  end
endmodule
