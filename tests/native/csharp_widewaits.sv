// Values wider than a register pair that live across a wait: arguments of tasks, forked tasks, class methods, functions
// that start them, arrays, records and local variables. Each is changed by the caller, or by the task, while it waits.
package widewaits_types;
  typedef struct packed {logic [99:0] a; logic [200:0] b;} packed_t;
  typedef struct {real r; int n; longint k[3];} record_t;
endpackage
module widewaits;
  import widewaits_types::*;
  typedef logic [511:0] w512; typedef int four_t [4];
  logic clk = 0; always #5 clk = ~clk;
  w512 m = 0, live; logic [127:0] small_; logic [64:0] odd; packed_t rec; four_t arr, from; record_t open_; int bad = 0, done = 0; longint total = 0;
  function automatic w512 pat(int k); for (int i = 0; i < 16; i++) pat[i*32+:32] = 32'(k * 32'h01010101 + i * 7); endfunction
  function automatic void check(string what, w512 a, w512 b); if (a !== b) begin bad++; $display("%s %h %h", what, a, b); end endfunction
  task automatic put(input w512 x); @(negedge clk); m = x; @(negedge clk); check("put", m, x); endtask
  task automatic odd_ones(input logic a, input logic [64:0] x, input byte b, input w512 y, input logic [127:0] z);
    logic [255:0] mine; mine = {z, z} ^ 256'(y); #1 x = x + 1; #1 y = y ^ 512'(x); #3 odd = x; small_ = z; m = y; mine = mine + 1; #1 total += longint'(a) + b; check("local", 512'(mine), 512'(({z, z} ^ 256'(y ^ 512'(x))) + 256'd1));
  endtask
  task automatic record(input packed_t p, input four_t q, input record_t o); #3 rec = p; #1 arr = q; #2 open_ = o; q[1] = 9; o.k[2] = 5; #1 done += q[1] + int'(o.k[2]); endtask
  task fixed(input w512 x); #2 m = x; #2 check("fixed", m, x); endtask
  virtual class base; pure virtual task go(input w512 x, input four_t y); endclass
  class child extends base;
    w512 kept; int s = 0;
    virtual task go(input w512 x, input four_t y); #2 kept = x; #1 foreach (y[i]) s += y[i]; endtask
    task many(input w512 x); fork begin #1 kept = kept ^ x; end begin automatic w512 v = x + 1; #2 kept = kept + v; end join endtask
    static task still(input logic [299:0] x, output logic [299:0] y); #1 y = ~x; endtask
  endclass
  child c = new; base b; logic [299:0] turned; w512 delayed;
  initial begin
    live = pat(1); fork put(live); #1 live = pat(9); join // The task has its own value
    check("m", m, pat(1));
    fork put(pat(2)); begin #30 put(pat(3)); end join
    live = pat(4); fork put(live); put(live); join_none
    #0 live = 0; wait fork; check("join_none", m, pat(4));
    odd_ones(1, 65'h1_2345_6789_abcd_ef01, 8'd3, pat(5), 128'hfeed_0000_1111_2222_3333_4444_5555_6666);
    check("odd", 512'(odd), 512'h1_2345_6789_abcd_ef02); check("small", 512'(small_), 512'hfeed_0000_1111_2222_3333_4444_5555_6666); check("turned", m, pat(5) ^ 512'h1_2345_6789_abcd_ef02);
    from = '{1, 2, 3, 4};
    fork record('{100'h9_8765, 201'h1_ffff_0000_1234}, from, '{2.5, 7, '{11, 12, 13}}); #1 from = '{0, 0, 0, 0}; join
    check("record", 512'(rec), 512'({100'h9_8765, 201'h1_ffff_0000_1234})); if (arr != '{1, 2, 3, 4} || open_.r != 2.5 || open_.k[2] != 13 || done != 14) bad++;
    fixed(pat(6)); b = c; b.go(pat(7), '{5, 6, 7, 8}); check("go", c.kept, pat(7)); if (c.s != 26) bad++;
    c.many(pat(8)); check("many", c.kept, (pat(7) ^ pat(8)) + pat(8) + 1);
    child::still(300'h5 << 200, turned); check("still", 512'(turned), 512'(300'(~(300'h5 << 200))));
    live = pat(10); delayed <= #4 live; live = 0; #5 check("delayed", delayed, pat(10));
    live = pat(11); m = #3 live; check("intra", m, pat(11));
    if (bad == 0 && total == 4) $display("WIDEWAITS_OK"); else $display("bad %0d %0d %0d", bad, total, done);
    $finish;
  end
endmodule
