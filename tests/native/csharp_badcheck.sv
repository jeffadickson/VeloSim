// VSIM-M10-QUAL-205. Zero is not the null activation sentinel.
class Data;
  rand int x;
endclass
module t;
  Data d;
  initial begin
    d=new;
    if (d.randomize(0)) $stop;
  end
endmodule
