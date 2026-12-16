// VSIM-M10-QUAL-219. Guarded widths, frozen state and aliasing.
class Field;
  rand bit [63:0] data;
  int unsigned width;
  constraint limit { if (64 > width) data < (64'd1 << width); }
endclass
class Bank;
  rand Field first, second;
  function new;
    first=new;
    second=new;
  endfunction
endclass
module t;
  Bank p;
  int high;
  bit [63:0] saved;
  initial begin
    p=new;
    p.srandom(321001);
    p.first.width=0;
    p.second.width=64;
    repeat (4096) begin
      if (!p.randomize()) $stop;
      if (p.first.data!=0) $stop;
      if (p.second.data[63]) high++;
    end
    if (high<1800 || high>2300) $stop;
    p.first.width=63;
    p.second.width=65;
    repeat (100) begin
      if (!p.randomize() || p.first.data[63]) $stop;
    end
    p.first.data=17;
    p.second.width=3;
    p.second.data=8;
    p.second.data.rand_mode(0);
    if (p.randomize() || p.first.data!=17 || p.second.data!=8) $stop;
    p.second.limit.constraint_mode(0);
    if (p.second.limit.constraint_mode()!=0) $stop;
    if (!p.randomize() || p.second.data!=8) $stop;
    p.second.limit.constraint_mode(1);
    if (p.second.limit.constraint_mode()!=1) $stop;
    p.second.data.rand_mode(1);
    if (!p.randomize() || p.second.data>7) $stop;
    p.second=null;
    p.srandom(123);
    if (!p.randomize()) $stop;
    saved=p.first.data;
    p.second=p.first;
    p.srandom(123);
    if (!p.randomize() || p.second.data!=saved) $stop;
    $display("SHIFT_LIMIT_OK");
    $finish;
  end
endmodule
