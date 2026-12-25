// Fixed arrays that are members of structures, passed whole to functions and tasks and copied
// to and from array variables (IEEE 1800-2023 7.6, 7.7). A structure of plain bits is one word;
// one with a string keeps each member on its own. Both must behave alike.
package shapes;
  typedef struct {
    int v[4];
    logic [7:0] tag;
  } rec;

  class box;
    rec r;
    function int total(input int a[4]);
      return a[0] + a[1] + a[2] + a[3];
    endfunction
    function void last_up(inout int a[4]);
      a[3]++;
    endfunction
    function int go();
      go = total(r.v);
      last_up(r.v);
      go += total(r.v);
    endfunction
  endclass
endpackage

interface bus;
  typedef struct {
    logic [7:0] b[4];
    logic p;
  } pay;
  pay q;
endinterface

module plus_one(input shapes::rec x, output shapes::rec y);
  function automatic void add(input int a[4], output int b[4]);
    foreach (a[i]) b[i] = a[i] + 1;
  endfunction
  always_comb begin
    y = x;
    add(x.v, y.v);
  end
endmodule

module csharp_recordarrays;
  import shapes::*;
  typedef struct {
    logic [99:0] w[2];
    logic signed [6:0] d[3:0];
    logic [3:0] m[2][0:2][3:0];
    bit f;
  } big;
  typedef struct {
    rec r[2];
    big b;
  } nest;
  typedef struct {
    rec r;
    string s;
    logic [2:0] d[3:0];
    big b;
    rec a[2];
  } mix;

  nest n;
  mix x;
  rec ra[3], o, s, z;
  box h;
  bus bi();
  int arr[4], i, changes;
  logic signed [6:0] dd[3:0];
  plus_one u(.x(ra[0]), .y(o));

  function automatic int sum(input int a[4]);
    sum = 0;
    foreach (a[k]) sum += a[k];
  endfunction
  // The formal runs the other way: elements still correspond from left to right.
  function automatic int digits(input int a[3:0]);
    return a[3] * 1000 + a[2] * 100 + a[1] * 10 + a[0];
  endfunction
  function automatic logic [99:0] wide(input logic [99:0] a[2]);
    return a[0] ^ a[1];
  endfunction
  function automatic void set_wide(output logic [99:0] a[2]);
    a[0] = 100'h123_4567_89ab_cdef_0123_4567;
    a[1] = '1;
  endfunction
  function automatic int ends(input logic signed [6:0] a[3:0]);
    return a[3] * 8 + a[0];
  endfunction
  function automatic int plane(input logic [3:0] a[0:2][3:0]);
    return a[0][3] * 100 + a[2][0];
  endfunction
  function automatic int cube(input logic [3:0] a[2][0:2][3:0]);
    cube = 0;
    foreach (a[p, q, r]) cube += a[p][q][r];
  endfunction
  function automatic int bytes(input logic [7:0] a[4]);
    return a[0] * 256 + a[3];
  endfunction
  function automatic int tiny(input logic [2:0] a[3:0]);
    return a[3] * 10 + a[0];
  endfunction
  function automatic void set_tiny(output logic [2:0] a[3:0]);
    a = '{1, 2, 3, 4};
  endfunction
  function automatic bit fill(output int a[4], input int k);
    foreach (a[j]) a[j] = k * j;
    return 1;
  endfunction
  function automatic rec make(input int k);
    make.v = '{k, k + 1, k + 2, k + 3};
    make.tag = 9;
  endfunction
  function automatic int first(input rec r);
    return r.v[0] * 10 + r.tag;
  endfunction
  function automatic void set(output rec r);
    r.v = '{9, 8, 7, 6};
    r.tag = 5;
  endfunction
  function automatic void bump(ref int a[4]);
    foreach (a[j]) a[j]++;
  endfunction
  task automatic slow(ref int a[4]);
    #1 a[0] = 77;
    #1 a[1] = 78;
  endtask
  task automatic late(output int a[4], input int k);
    #2;
    a = '{k, k, k, k};
  endtask
  task check(input int got, input int expected, input int line);
    if (got !== expected) $fatal(1, "line %0d: %0d, not %0d", line, got, expected);
  endtask

  always @(ra[2].v[0]) if ($time > 1) changes++;

  initial begin
    n.r[1].v = '{1, 2, 3, 4};
    check(sum(n.r[1].v), 10, `__LINE__);
    check(digits(n.r[1].v), 1234, `__LINE__);
    set_wide(n.b.w);
    if (n.b.w[0] !== 100'h123_4567_89ab_cdef_0123_4567 || wide(n.b.w) !== ~n.b.w[0] || n.b.f) $fatal(1, "wide %h", n.b.w[0]);
    n.b.d = '{-5, 1, 2, -3};
    check(ends(n.b.d), -43, `__LINE__);
    dd = n.b.d;
    check(dd[3] + dd[2] * 10, 5, `__LINE__);
    foreach (n.b.m[p, q, r]) n.b.m[p][q][r] = p * 7 + q * 3 + r;
    check(cube(n.b.m), 176, `__LINE__);
    check(plane(n.b.m[1]), 1013, `__LINE__);
    i = 1;
    check(sum(n.r[i].v), 10, `__LINE__);
    if (fill(n.r[i].v, 3)) check(sum(n.r[1].v), 18, `__LINE__);
    check(n.r[1].tag, 0, `__LINE__);
    bump(n.r[1].v);
    check(sum(n.r[1].v), 22, `__LINE__);

    // Between a word and the same structure stored member by member.
    x.r = n.r[1];
    x.b = n.b;
    x.s = "s";
    check(sum(x.r.v), 22, `__LINE__);
    check(cube(x.b.m), 176, `__LINE__);
    check(plane(x.b.m[1]), 1013, `__LINE__);
    if (wide(x.b.w) !== wide(n.b.w) || !(x.r == n.r[1]) || x.r != n.r[1]) $fatal(1, "record copy");
    bump(x.r.v);
    check(digits(x.r.v), 2 * 1000 + 5 * 100 + 8 * 10 + 11, `__LINE__);
    if (x.r == n.r[1]) $fatal(1, "different records");
    z = x.r;
    check(sum(z.v), 26, `__LINE__);
    set(x.r);
    check(first(x.r), 95, `__LINE__);
    x.a[1] = z;
    check(first(x.a[1]), 10 * z.v[0], `__LINE__);
    n.r[0] = x.a[1];
    check(sum(n.r[0].v), 26, `__LINE__);
    x.d = '{4, 5, 6, 7};
    check(tiny(x.d), 47, `__LINE__);
    set_tiny(x.d);
    check(tiny(x.d), 14, `__LINE__);

    // Interfaces, objects, ports and tasks that wait.
    bi.q.b = '{1, 2, 3, 4};
    check(bytes(bi.q.b), 260, `__LINE__);
    h = new;
    h.r.v = '{5, 6, 7, 8};
    check(h.go(), 53, `__LINE__);
    check(sum(h.r.v), 27, `__LINE__);
    ra[0].v = '{10, 20, 30, 40};
    #1 check(sum(o.v), 104, `__LINE__);
    ra[2].v = '{0, 0, 0, 0};
    ra[2].tag = 3;
    #1;
    slow(ra[2].v);
    check(ra[2].v[0] * 100 + ra[2].v[1], 7778, `__LINE__);
    late(ra[2].v, 5);
    #1 check(sum(ra[2].v) * 10 + ra[2].tag, 203, `__LINE__);
    check(changes, 2, `__LINE__);

    // Whole copies and comparisons.
    arr = ra[0].v;
    if (arr != ra[0].v || ra[2].v == arr) $fatal(1, "array comparison");
    arr[1] = 21;
    ra[1].v = arr;
    check(digits(ra[1].v), 10000 + 2100 + 300 + 40, `__LINE__);
    s = make(3);
    check(sum(s.v), 18, `__LINE__);
    $display("RECORD_ARRAYS_OK");
    $finish;
  end
endmodule
