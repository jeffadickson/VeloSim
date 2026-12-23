// VSIM-M10-QUAL-206. Bind a middle field of immutable storage on every draw.
typedef struct {bit [3:0] high_bits; int code; bit [5:0] low_bits;} Record;
class C;
  Record cfg;
  rand int value;
  constraint copy {value == cfg.code;}
endclass
module t;
  C c;
  initial begin
    c=new;
    c.cfg.high_bits=10;
    c.cfg.low_bits=33;
    c.cfg.code=-37;
    if(!c.randomize() || c.value!=-37 || c.cfg.code!=-37) $stop;
    c.cfg.code=42;
    if(!c.randomize() || c.value!=42 || c.cfg.code!=42) $stop;
    if(c.cfg.high_bits!=10 || c.cfg.low_bits!=33) $stop;
    $display("MEMBER_STATE_OK");
    $finish;
  end
endmodule
