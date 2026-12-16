// VSIM-M10-QUAL-201. The destination precedes its inputs in storage.
// Inputs are new candidates, while mask is live state. The method can
// project any formal and each bound must be evaluated once per draw.
class Packet;
  rand int y, unused, x;
  function int project(input int a, input int b); project=b; endfunction
  constraint limits { x inside {[4'd1:4'd9]}; }
  constraint derive { y==project(unused,x); }
endclass
class Masked;
  rand bit [7:0] y;
  bit [7:0] mask;
  function bit [7:0] low(input bit [7:0] a); return a & 8'hf0; endfunction
  function bit [7:0] high(input bit [7:0] a); return a | 8'h0f; endfunction
  constraint bounds { y>=low(mask); y<=high(mask); }
endclass
module t;
  Packet p;
  Masked m;
  initial begin
    p=new;
    p.x=99;
    m=new;
    repeat (32) begin
      if (!p.randomize() || p.x<1 || p.x>9 || p.y!=p.x) $stop;
      m.mask=m.mask+8'h31;
      if (!m.randomize() || (m.y & 8'hf0)!=(m.mask & 8'hf0)) $stop;
    end
    p.y=23;
    p.y.rand_mode(0);
    p.x=55;
    if (p.randomize() || p.y!=23 || p.x!=55) $stop;
    $display("FUNCTION_BOUNDS_OK");
    $finish;
  end
endmodule
