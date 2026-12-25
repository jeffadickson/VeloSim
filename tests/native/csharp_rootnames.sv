// Names that start at $root.
module leaf #(parameter int P = 4);
  int v = 7; logic [7:0] a [3]; event ev; int hits = 0;
  localparam int L = P * 2;
  typedef struct packed { logic [3:0] hi, lo; } s_t; s_t st = 8'h5a;
  function automatic int f(int x); return x + v; endfunction
  function int g(); return v; endfunction
  task automatic put(input int x, output int y); v = x; y = x + 1; endtask
  task waits(int d); #d v = v + 1; endtask
  function void bump(); hits++; endfunction
  always @(ev) hits += 10;
  if (P > 0) begin : gen int w = 3; function int h(int x); return x * w; endfunction end
  initial begin : blk int z; z = 5; end
endmodule
module first;
  leaf #(.P(6)) u();
  leaf us[2]();
  int r; int v2 = 1; bit done = 0;
  wire [31:0] net = $root.first.u.v + 1;
  function int own(int x); return x * 3; endfunction
  initial begin
    #1;
    $display("%0d %0d %0d", $root.first.own(2), $root.first.u.f(1), $root.first.u.g());
    $root.first.u.put(20, r); $display("%0d %0d %0d", r, $root.first.u.v, net);
    $root.first.u.v = 9; $root.first.u.a[1] = 8'h3c; $root.first.v2 <= 4; #1;
    $display("%0d %h %h %0d", $root.first.u.v, $root.first.u.a[1], $root.first.u.a[1][5:2], $root.first.v2);
    $display("%0d %0d %h", $root.first.u.P, $root.first.u.L, $root.first.u.st.hi);
    $root.first.u.waits(3); $display("%0d %0t", $root.first.u.v, $time);
    $root.first.u.bump(); void'($root.first.u.g()); -> $root.first.u.ev; #1 $display("%0d", $root.first.u.hits);
    $display("%0d %0d %0d", $root.first.u.gen.w, $root.first.u.gen.h(4), $root.first.u.blk.z);
    $root.first.us[1].put(50, r); $display("%0d %0d %0d", $root.first.us[1].v, $root.first.us[0].v, $root.first.us[1].f(2));
    force $root.first.u.v = 77; #1 $display("%0d", $root.first.u.g()); release $root.first.u.v;
    disable $root.first.u.blk; done = 1;
  end
endmodule
interface ifc; logic [7:0] d; function int twice(); return 2 * d; endfunction endinterface
module other; int k = 3; function int f(); return k; endfunction endmodule
module adder(input [7:0] x, output [7:0] y); assign y = x + 8'd1; endmodule
module mid; int n = 0; int top = 99;
  always @(posedge $root.top.clk) n <= n + 1;
  function int up(); return $root.top.base + $root.top.addb(1); endfunction
endmodule
module top;
  bit clk = 0; int base = 40; string s = "abc"; int q[$] = '{4, 5, 6}; int m[string]; int un[2][3];
  typedef enum {A, B, C} e_t; e_t e = B; real rr = 1.5;
  typedef struct {int a; string b;} us_t; us_t us;
  ifc i(); ifc ia[2](); virtual ifc vi; mid mi(); wire [7:0] y;
  adder sb(.x($root.top.i.d), .y);
  function int addb(int x); return x + base; endfunction
  class c; int v = 8; function int g(int x); return v + x; endfunction static int sv = 2; endclass
  c h = new;
  other o();
  always #5 clk = ~clk;
  initial begin
    wait ($root.first.done);
    vi = $root.top.i; $root.top.i.d = 8'h21; #1 $display("%h %0d %0d %h", vi.d, vi.twice(), $root.top.i.twice(), y);
    $root.top.ia[1].d = 7; vi = $root.top.ia[1]; $display("%0d %0d", vi.d, $root.top.ia[1].twice());
    $display("%0d %s %0d", $root.top.s.len(), $root.top.s.substr(1, 2), $root.top.q.size());
    $root.top.q.push_back(9); $display("%0d %0d %0d", $root.top.q[3], $root.top.q.pop_front(), $root.top.q.sum());
    $root.top.m["x"] = 12; $display("%0d %0d", $root.top.m.exists("x"), $root.top.m["x"]);
    $root.top.un[1][2] = 6; $display("%0d", $root.top.un[1][2]);
    $display("%s %0d %0d", $root.top.e.name(), $root.top.e.next(), $bits($root.top.i.d));
    $root.top.us.b = "zz"; $root.top.us.a = 3; $display("%s %0d %.1f", $root.top.us.b, $root.top.us.a, $root.top.rr * 2);
    $display("%0d %0d %0d", $root.top.h.v, $root.top.h.g(2), $root.top.mi.up());
    @(negedge $root.top.clk); $display("%0d %0d", $root.top.mi.n, $root.top.o.f());
    foreach ($root.top.q[j]) $write("%0d ", $root.top.q[j]); $display;
    wait ($root.top.mi.n == 2) $display("%0t", $time);
    $finish;
  end
endmodule
