// DPI-C argument types, open arrays and per-instance exports. C side: csharp_dpimarshal.cpp.
package p;
  typedef bit [15:0] half_t;
  typedef logic [69:0] wide_t;
  typedef struct packed { byte hi; byte lo; } pair_t;
  import "DPI-C" function int c_scalars(input byte unsigned b, input shortint s, input longint l,
                                        input real r, input shortreal f, input string t);
  import "DPI-C" function void c_vectors(input half_t h, input wide_t w, input pair_t s,
                                         output wide_t inverted, inout half_t swapped);
  import "DPI-C" function chandle c_handle(input chandle old);
  import "DPI-C" function int c_handles(input chandle h[2]);
  import "DPI-C" function void c_fixed(input int v[3][2], output shortint o[2], output string s[2]);
  import "DPI-C" function int c_open(input int v[], inout int w[][]);
  import "DPI-C" c_system = function int \$c_sys (input int v);
  class user;
    int got;
    function new(int v); got = twice(v); endfunction
  endclass
  function automatic int twice(int v); return v * 2; endfunction
endpackage

module leaf #(parameter int ID = 0);
  import "DPI-C" context function int c_call(input int v);
  export "DPI-C" function leaf_id;
  int seen;
  function int leaf_id(input int v, output int id); seen = v; id = ID; return ID * 100 + v; endfunction
endmodule

module t;
  import p::*;
  leaf #(.ID(3)) x();
  leaf #(.ID(4)) y();
  bit bad;
  half_t h;
  wide_t w;
  pair_t s;
  chandle hs[2][2];
  int grid[2][3][2];
  shortint o[2];
  string names[2];
  int dyn[];
  int open[2:1][-1:1];
  user u;
  task check(input bit ok, input int id);
    if (!ok) begin bad = 1; $display("FAIL %0d", id); end
  endtask
  initial begin
    check(c_scalars(8'd200, -16'sd3, 64'h1_0000_0002, 2.5, 0.25, "text") == 1, 1);
    h = 16'h12ab;
    s = '{hi: 8'h11, lo: 8'h22};
    c_vectors(h, 70'h2a_0123_4567_89ab_cdef, s, w, h);
    check(w == ~70'h2a_0123_4567_89ab_cdef, 2);
    check(h == 16'hab12, 3);
    hs[1][0] = c_handle(null);
    hs[1][1] = c_handle(hs[1][0]);
    check(hs[1][0] != null && c_handles(hs[1]) == 1, 4);
    foreach (grid[i, j, k]) grid[i][j][k] = i * 100 + j * 10 + k;
    c_fixed(grid[1], o, names);
    check(o[0] == 121 && o[1] == -100 && names[0] == "one" && names[1] == "two", 5);
    dyn = new[4];
    foreach (dyn[i]) dyn[i] = i + 1;
    foreach (open[i, j]) open[i][j] = i * 10 + j;
    check(c_open(dyn, open) == 10, 6);
    check(open[2][-1] == -19 && open[1][1] == -11, 7);
    check($c_sys(4) == 5, 8);
    check(x.c_call(5) == 305 && y.c_call(6) == 406, 9);
    check(x.seen == 5 && y.seen == 6, 10);
    u = new(21);
    check(u.got == 42, 11);
    if (!bad) $write("DPIMARSHAL_OK");
    $finish;
  end
endmodule
