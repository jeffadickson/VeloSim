// A drive of a clocking output between two clocking events takes effect at the next event, after the output's skew
// (IEEE 1800-2023 14.16): in functions, methods and forks, for bits, elements and fields, and through virtual interfaces,
// where the instance that the variable names at the time of the drive counts. Verilator 5.050 prints the same lines.
`timescale 1ns/1ps
interface bus(input logic clk);
  logic v = 0;
  logic [7:0] w = 0;
  clocking cb @(posedge clk); output #0 v; output #1 w; endclocking
endinterface
package drivers;
  class Driver;
    virtual bus b;
    int n = 0;
    function new(virtual bus x); b = x; endfunction
    virtual function void put(input logic x); b.cb.v <= x; b.cb.w <= {4{x, 1'b1}}; n++; endfunction
  endclass
  class Inverted extends Driver;
    function new(virtual bus x); super.new(x); endfunction
    virtual function void put(input logic x); super.put(!x); endfunction
  endclass
endpackage
module t;
  import drivers::*;
  logic clk = 0, x = 0, y = 0, z = 0, w = 0, u = 0, f = 0;
  logic [3:0] n = 0, m = 0, a = 0;
  logic [7:0] mem[4];
  logic [98:0] big = 0;
  struct packed { logic [3:0] hi; logic lo; } s = 0;
  clocking cb @(posedge clk);
    output #0 x, y, w, s, mem;
    output #1 z, a;
    output #2 u, big;
    output #0 count = n;
    output #0 f;
  endclocking
  bus i(clk);
  bus j(clk);
  Driver d[2];
  Inverted other;
  class K; static function void put(input logic v); cb.u <= v; endfunction endclass
  function int both(input logic v); cb.x <= v; cb.y <= !v; return v + 1; endfunction
  function automatic void deep(input int k); if (k > 0) deep(k - 1); else cb.w <= !w; endfunction
  function void forked(input logic v); fork cb.z <= v; join_none endfunction
  function void parts(input int k); cb.a[k % 4] <= k[2]; cb.mem[k % 4][k % 3 +: 2] <= 3; cb.s.hi <= k[3:0]; cb.big[k * 3 +: 40] <= 40'(k); endfunction
  function void half(input logic v); if (v) cb.f <= !f; endfunction
  initial begin
    foreach (mem[k]) mem[k] = 0;
    d[0] = new(i);
    other = new(j);
    d[1] = other;
    #41 d[0].b = j; // Drives that have been made still go to the first instance
    #20 d[0].b = i;
  end
  always @(negedge clk) begin
    m <= m + both(n[0]);
    deep(3);
    foreach (d[k]) if (d[0].b != d[1].b || k == 0) d[k].put(n[1]);
    forked(n[1]);
    K::put(n[2]);
    parts(n + 1);
    half(n[0]);
    cb.s.lo <= n[1];
  end
  always_ff @(negedge clk) cb.count <= n + 1;
  always #5 clk = ~clk;
  always @(posedge clk or negedge clk) begin
    #1ps $display("%0t x%b y%b z%b w%b u%b f%b n%0d m%0d a%b s%b i%b,%h j%b,%h %h %p", $time, x, y, z, w, u, f, n, m, a, s, i.v, i.w, j.v, j.w, big, mem);
    if (clk) #2 $display("%0t z%b u%b a%b %h %h %h", $time, z, u, a, i.w, j.w, big);
  end
  initial #93 $finish;
endmodule
