// %p of structures and objects at any depth, and whole arrays held in structures.
interface bus; int y; endinterface
module t;
  typedef struct { int a; bit b; } pair_t;
  typedef struct { pair_t p; pair_t q[2][2]; logic [79:0] w; } flat_t;
  typedef struct { string s; pair_t p[2]; int k[2]; string n[2][2]; real r; logic [69:0] v[1:0]; } mixed_t;
  class Leaf; int x; endclass
  class Holder; pair_t p; flat_t f; mixed_t m; Leaf l[2]; string n[2][2]; virtual bus b[2][1]; int q[$]; endclass
  class Grid;
    Leaf l[2][3]; string s[2][2]; real r[1:0][2]; logic [99:0] w[2][2]; Grid next;
    function void fill(int i); l[i][2] = new; l[i][2].x = i + 5; endfunction
  endclass
  flat_t f; mixed_t m, other; Holder h; Grid g; bus b0(); Leaf l[2][3];
  virtual bus v[2][3];
  int i, plain[1:0];
  string names[2][2];
  initial begin
    f.p.a = 5; f.q[1][0].b = 1; f.w = 80'h1234_0000_0000_0000_0001;
    $display("%p", f); $display("%p", f.p); $display("%h", f.p);
    m = '{"a", '{'{1, 1}, '{2, 0}}, '{3, 4}, '{'{"b", "c"}, '{"d", "e"}}, 1.5, '{70'h3f_ffff_ffff_ffff_ffff, 2}};
    $display("%p", m); $display("%p", m.p); $display("%p", m.p[1]);
    other.k = m.k; other.n = m.n; plain = m.k; names = m.n;
    if (plain[1] != 3 || plain[0] != 4 || other.n[1][0] != "d" || names[0][1] != "c" || other.k[1] != 4) $stop;
    m.k = '{m.k[1], m.k[0]};
    if (m.k[0] != 4 || m.k[1] != 3) $stop;
    m.k = plain; m.n = '{default: "z"};
    if (m.k[0] != 3 || m.n[1][1] != "z") $stop;
    h = new; h.l[1] = new; h.b[1][0] = b0; h.q.push_back(7);
    $display("%p", h);
    // Several fixed dimensions of values that are not plain words.
    i = 1; g = new; g.next = new; g.fill(1); g.next.fill(0);
    if (g.l[i][2].x != 6 || g.next.l[0][i + 1].x != 5 || g.l[0][2] != null || g.l[i + 5][0] != null) $stop;
    g.next.l[i][0] = g.l[1][2]; g.next.l[1][0].x = 9;
    if (g.l[1][2].x != 9) $stop;
    g.s[i][0] = "s"; g.r[i][1] = 2.5; g.w[i][1] = 100'h8 << 96; g.w[0][i][3] = 1;
    if (g.s[1][0] != "s" || g.s[0][i] != "" || g.r[1][1] != 2.5 || g.w[1][1][99:96] != 8 || g.w[0][1] != 8) $stop;
    l[i][2] = new; l[1][i + 1].x = 3; v[i][2] = b0; b0.y = 4; v[1][i + 1].y++;
    if (l[1][2].x != 3 || b0.y != 5 || v[0][2] != null) $stop;
    $display("RECORDTEXT_OK");
    $finish;
  end
endmodule
