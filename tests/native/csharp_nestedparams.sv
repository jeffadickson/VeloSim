// Types of parameterized classes that lead through other parameterized classes, and fields over 64 bits.
package pkg;
  typedef logic [6:0] seven_t;
  class beat #(int W = 8); logic [W-1:0] id; typedef logic [W:0] more_t; endclass
  class drv #(int W = 8); typedef beat #(W) beat_t; typedef beat #(.W(W+1)) next_t; typedef seven_t s_t; beat_t last; function void put(beat_t b); last = b; endfunction endclass
  class mst #(int W = 8);
    typedef drv #(.W(W)) drv_t; typedef drv_t::beat_t beat_t; typedef drv_t::next_t::more_t wide_t; typedef pkg::seven_t p_t;
    typedef drv_t::s_t s_t;
    drv_t d = new;
    function int run(); beat_t b = new; wide_t w = '1; s_t s = '1; p_t p = '1; b.id = '1; d.put(b); return $bits(w) * 100000 + $bits(b.id) * 1000 + $bits(s) * 100 + $bits(p); endfunction
  endclass
  class pair #(int A = 100, int B = 3); logic [A-1:0] d; bit [B-1:0] e; function logic [A-1:0] inv(); return ~d; endfunction endclass
endpackage
module t;
  import pkg::*;
  mst #(5) a; mst #(33) b; mst c; pair p = new; pair #(70, 80) q = new;
  initial begin a = new; b = new; c = new;
    $display("%0d %0d %0d", a.run(), b.run(), c.run()); $display("%h %h %h", a.d.last.id, b.d.last.id, c.d.last.id); p.d = 7; q.d = 8; q.e = '1; $display("%h %h %h", p.inv(), q.inv(), q.e); $finish; end
endmodule
