// Parts of packed arrays and structures that belong to an object, reached through a handle
// (IEEE 1800-2023 7.4, 8.4), and nonblocking stores to parts of an object (10.4.2).
module csharp_packedproperties;
  typedef struct packed {
    logic [3:0] a;
    logic [1:0][3:0] b;
  } field;
  typedef struct {
    string name;
    logic [15:0] v;
    logic [3:0][7:0] l;
  } mixed;

  class base;
    logic [3:0][7:0] a;
  endclass

  class item extends base;
    static logic [3:0][7:0] shared;
    static logic [1:0][7:0] rows[2];
    field [3:0] s;
    field [1:0] sa[2];
    logic [7:4] x;
    logic [0:3][7:0] up;
    logic [1:0][95:0] w;
    logic [3:0][7:0] q[$];
    logic [3:0][7:0] m[string];
    logic [1:0][7:0] md[2][3];
    logic [1:0][7:0] d[];
    logic [15:0] n;
    int k[2];
    mixed r, ra[2];
    item next;

    function void store();
      super.a[3] = 8'h99;
      this.a[2] = 8'h88;
      a[1][3:0] = 7;
    endfunction

    function void later();
      a[2][3:0] <= 4'h1;
      n[7:4] <= 5;
      r.v[3:0] <= 6;
      r.l[1] <= 8'h77;
      k[1] <= 4;
    endfunction
  endclass

  class sized #(int W = 8);
    logic [1:0][W-1:0] a;
  endclass

  item h, hs[2];
  sized #(4) z;
  mixed ma[2];
  logic [3:0] u;
  int i = 1;

  task check(input string got, input string expected, input int line);
    if (got != expected) $fatal(1, "line %0d: %s, not %s", line, got, expected);
  endtask

  task automatic produce(output logic [7:0] x);
    x = 8'ha5;
  endtask

  initial begin
    h = new;
    h.next = new;
    hs[1] = h;
    h.a = 0;
    h.store();
    check($sformatf("%h %h %h", h.a, h.a[2], h.a[i][3:0]), "99880700 88 7", `__LINE__);
    hs[1].a[0] = 8'h77;
    hs[i].a[i]++;
    check($sformatf("%h %h", hs[i].a, hs[1].a[1]), "99880877 08", `__LINE__);
    {h.a[3], h.a[0]} = 16'h1234;
    check($sformatf("%h", h.a), "12880834", `__LINE__);
    foreach (h.a[j]) h.a[j] = 8'(j);
    check($sformatf("%h", h.a), "03020100", `__LINE__);
    h.next.a = 0;
    h.next.a[i][i+:4] = 4'hf;
    h.next.a[3:2] = 16'habcd;
    check($sformatf("%h %h", h.next.a, h.next.a[3-:2]), "abcd1e00 abcd", `__LINE__);

    h.s = 0;
    h.s[1].a = 5;
    h.s[i+1].b[1] = 6;
    h.s[3] = 12'habc;
    check($sformatf("%h %h %h %h", h.s, h.s[2].b, h.s[3].b[0], h.s[i]), "abc060500000 60 c 500", `__LINE__);
    h.sa[1] = 0;
    h.sa[1][0].b[1] = 7;
    h.sa[i][1] = 12'h321;
    check($sformatf("%h %h %h", h.sa[1], h.sa[1][1].b, h.sa[i][i].b[0][1:0]), "321070 21 1", `__LINE__);
    h.x = 0;
    h.x[5] = 1;
    h.up = 32'h01020304;
    h.up[1] = 8'hee;
    check($sformatf("%b %h %h", h.x, h.up, h.up[0]), "0010 01ee0304 01", `__LINE__);
    h.w = 0;
    h.w[1] = 96'h123456789abcdef012345678;
    h.w[0][95:64] = 32'hdeadbeef;
    check($sformatf("%h %h", h.w, h.w[1][71:0]), "123456789abcdef012345678deadbeef0000000000000000 789abcdef012345678", `__LINE__);

    h.q.push_back(32'h11223344);
    h.q.push_back(32'h55667788);
    h.q[1][2] = 8'haa;
    h.q[$][0][3:0] = 1;
    check($sformatf("%h %h %h", h.q[1], h.q[0][3], h.q[i][i][7:4]), "55aa7781 11 7", `__LINE__);
    h.m["z"] = 32'h01020304;
    h.m["z"][1] = 8'hff;
    check($sformatf("%h %h", h.m["z"], h.m["z"][2]), "0102ff04 02", `__LINE__);
    h.md[1][2] = 0;
    h.md[i][2][1] = 8'h66;
    h.md[1][2][0][i+:2] = 3;
    check($sformatf("%h %h", h.md[1][2], h.md[1][2][i]), "6606 66", `__LINE__);
    h.d = new[2];
    h.d[1] = 0;
    h.d[1][i] = 8'h31;
    produce(h.d[1][0]);
    check($sformatf("%h %h", h.d[1], h.d[1][1]), "31a5 31", `__LINE__);

    item::shared = 0;
    item::shared[2] = 8'h12;
    h.shared[1] = 8'h34;
    produce(h.shared[3]);
    check($sformatf("%h %h", item::shared, h.shared[2]), "a5123400 12", `__LINE__);
    item::rows[1] = 0;
    item::rows[1][1] = 8'h77;
    check($sformatf("%h", h.rows[1]), "7700", `__LINE__);
    z = new;
    z.a = 0;
    z.a[1] = 5;
    check($sformatf("%h %h %0d", z.a, z.a[1], $bits(z.a[1])), "50 5 4", `__LINE__);

    h.a = 0;
    h.n = 0;
    h.w = 0;
    h.r.v = 0;
    h.r.l = 0;
    h.k = '{0, 0};
    h.ra[1].v = 0;
    ma[1].v = 0;
    h.later();
    h.a[1] <= 8'h42;
    h.n[3:0] <= 1;
    h.w[1][i+:72] <= '1;
    h.r.v[9:8] <= 3;
    h.ra[i].v[7:4] <= 2;
    ma[i].v[3:0] <= 7;
    h.k[0] <= h.k[1] + 3;
    {u, h.n[15:12]} <= 8'hab;
    check($sformatf("%h %h %h %h %h %h %h", h.a, h.n, h.w, h.r.v, h.r.l, h.ra[1].v, ma[1].v),
          {"00000000 0000 ", {48{"0"}}, " 0000 00000000 0000 0000"}, `__LINE__);
    check($sformatf("%0d %0d", h.k[0], h.k[1]), "0 0", `__LINE__);
    hs[0] = h;
    h = null;
    i = 0;
    #1 h = hs[0];
    check($sformatf("%h %h %h %h %h %h %h", h.a, h.n, h.w, h.r.v, h.r.l, h.ra[1].v, ma[1].v),
          {"00014200 b051 ", {5{"0"}}, "1", {17{"f"}}, "e", {24{"0"}}, " 0306 00007700 0020 0007"}, `__LINE__);
    check($sformatf("%0d %0d %h", h.k[0], h.k[1], u), "3 4 a", `__LINE__);
    $display("PACKED_PROPERTIES_OK");
    $finish;
  end
endmodule
