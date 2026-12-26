// Reductions, searches and sorts of signed and wide elements, and queues inside of maps, arrays and queues.
// Assignment patterns with concatenations as items.
// Verilator 5.050 prints the same where it reads the source; the rest follows IEEE 1800-2023 7.12.
`timescale 1ns/100ps
module k6;
  typedef struct packed {logic [7:0] a; logic [3:0] b;} s_t;
  longint q[$]; s_t s[$]; logic [95:0] w[$]; logic b[$]; logic signed [69:0] g[$]; logic signed [11:0] h[$], hf[3]; logic [95:0] wf[2]; logic [95:0] wm[int];
  logic [69:0] gd[];
  initial begin #10;
    q.push_back(300); q.push_back(-7); s.push_back('{1,2}); s.push_back('{255,2}); w.push_back(96'h7<<60); w.push_back(9); w.push_back(96'h1<<90);
    b.push_back(1); b.push_back(1); g.push_back(-5); g.push_back(3); g.push_back(70'sd1 <<< 66); h.push_back(-1); h.push_back(4); h.push_back(-300);
    hf[0] = -3; hf[1] = 5; hf[2] = 100; wf[0] = 96'h1 << 80; wf[1] = 5; wm[3] = 96'h1 << 70; wm[-4] = 6; gd = new[2]; gd[0] = 7; gd[1] = 70'h1 << 69;
    $display("%0d", q.sum with (32'(item)));
    $display("%0d", q.sum with (item + 1));
    $display("%0d", q.xor with (item[7:0]));
    $display("%0d", s.sum with (item.a));
    $display("%0d", s.sum with (int'(item.a)));
    $display("%0d %0d", q.sum with (item.index), s.sum with (item.index));
    $display("%h", w.sum with (item));
    $display("%h", w.sum with (item ^ 96'h3));
    $display("%0d", w.sum with (int'(item)));
    $display("%0d", b.sum with (int'(item)));
    $display("%0d", q.and with (16'(item)));
    $display("%0d", q.product with (64'(item)));
    $display("%h %h %h %h %h", w.sum, w.xor, w.or, w.and, w.product);
    $display("%h %h %h", wf.sum, wm.sum, gd.xor);
    $display("%0d %0d", g.sum, g.sum with (item));
    $display("%p %p %p %p", g.min, g.max, h.min, h.max);
    $display("%p %p", hf.min, wf.max);
    g.sort; $display("%p", g); g.rsort; $display("%p", g); h.sort; $display("%p", h); h.rsort; $display("%p", h);
    g.sort with (-item); $display("%p", g);
    w.sort; $display("%p", w); w.rsort; $display("%p", w); hf.sort; $display("%p", hf);
    w = w.unique; $display("%p", w.size());
    w.sort with (item[40:0]); $display("%p", w);
    $display("%0d", h.sum with (item > 0 ? 100'(item) : 100'd0));
  end
endmodule
module k7;
  int q[$]; logic [95:0] w[$]; int r[$]; string s[$];
  function int count(int a[$]); return a.size(); endfunction
  initial begin #20;
    q.push_back(3); q.push_back(3); q.push_back(-8); q.push_back(4); w.push_back(5); w.push_back(96'h1<<90); w.push_back(5);
    $display("%p %p", q.unique, w.unique);
    $display("%p %p", q.unique_index, w.unique_index);
    $display("%p", q.find with (item > 2));
    $display("%p", q.find_index with (item > 2));
    $display("%p", w.find with (item > 6));
    $display("%p", q.min with (-item));
    r = q.find with (item == 3); $display("%0d", r.size());
    $display("%0d", count(q.unique) + q.unique.size());
    $display("%0d", count(q.find with (item > 0)));
    $display("%0d %0d %p", count(q.min), count(q.max with (-item)), q.max);
  end
endmodule
module p1;
  typedef struct packed {logic [5:0] a; logic [4:0] b;} s_t;
  class c; s_t [3:0] f [2] = '{default:'0}; logic [3:0][7:0] g[2] = '{default:'0};
    function int go(int i, int j); f[i][j].b = 5'(i * 3 + j + 9); g[i][j] = 8'(i + j * 7); f[i][j][8:7] = 2'b11; return int'(f[i][j].b) + int'(f[i]) + int'(g[i][j]) + int'(f[i][j]) + int'(f[i][j][9:2]); endfunction
  endclass
  s_t [3:0] m[byte]; s_t [3:0] q[$]; s_t [3:0] d[];
  c o; s_t [3:0] v = 44'h123456789ab; byte k = -3; int i = 2;
  initial begin #30;
    o = new; $display("%0d %0d", o.go(1, 2), o.go(0, 3)); $display("%h %h", o.f[1], o.f[0][3].b);
    m[k] = v; $display("%h %h %h", m[k], m[k][1], m[k][i].b); m[k][1].b = 3; m[k][i] = 9; $display("%h", m[k]);
    q.push_back(v); q[0][1].a = 1; $display("%h %h %h", q[0], q[0][i], q[$][1].a);
    d = new[2]; d[1] = v; d[1][3] = 5; d[1][0].b = 7; $display("%h %h %h", d[1], d[1][i], d[1][i][3:1]);
  end
endmodule
module p2;
  int m[byte][$]; string s[int][$]; logic [95:0] w[int][$]; int n = 0; byte k; logic clk = 0; logic [31:0] r7 = 0; int r = 0;
  always @(posedge clk) begin
    if (m.exists(-3) && m[-3].size() > 0) r7 <= m[-3][$];
    if (m.exists(4)) m.delete(4);
    r <= m.num() + m[-3].size();
  end
  initial begin #40;
    m[-3].push_back(4); m[-3].push_front(6); m[4].push_back(1); m[5].push_back(1); w[1].push_back(96'h1 << 90); w[1].push_back(3); s[2].push_back("ab");
    m.delete(5); $display("%0d %0d", m.num(), m[-3].pop_back()); w[1].sort; $display("%h %h", w[1][0], w[1].pop_back());
    if (m.first(k)) do $display("%0d", k); while (m.next(k));
    #1 clk = 1; #1 $display("%0d %0d", r7, r); m[-3].insert(0, 9); m[-3].delete(1); $display("%p", m[-3]); m[-3].reverse; m[-3].delete; $display("%0d %0d", m[-3].size(), m.num());
    m.delete; $display("%0d", m.size()); foreach (w[i, j]) $display("%0d %0d %h", i, j, w[i][j]); $display("%s", s[2][0]);
  end
endmodule
module w2;
  class c; logic [0:7][3:0] f [3] = '{default:32'h1}; int g[2] = '{1, 2}; endclass
  c h, k; logic [31:0] x = 9; logic [0:7][3:0] m[3] = '{1, 2, 3};
  initial begin #50; h = new; k = new;
    h.f = '{x, k.f[1], 5}; $display("%p", h.f);
    h.f = '{h.f[2], k.f[1] + 3, h.f[0]}; $display("%p", h.f);
    h.f = '{h.f[2], {4'd0, h.f[1][3]}, k.f[x[1:0]][2:4]}; $display("%p", h.f);
    m = '{m[2], m[1], m[0]}; $display("%p", m); m = '{h.f[0], 6, {m[1], m[2]}}; $display("%p", m);
  end
endmodule
module n1; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #100; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); m[k].insert(1, 5); a[1].insert(0, n); #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n2; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #120; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); m[k].delete(1); a[1].delete(0); #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n3; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #140; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); m[k].reverse; a[1].sort; a[1].rsort; #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n4; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #160; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); m[k].sort; m.delete(4); n = m.num(); #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n5; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #180; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); q = m[k]; a[1] = q; #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n6; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #200; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); q = m[k].find with (item > 4); #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n7; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #220; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); n = m[k].sum with (item * 2); #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n8; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #240; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); q = m[k].min; q = a[1].max; #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n9; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #260; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); m[k] = m[k][1:$]; a[1] = {a[1], 5}; #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n10; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #280; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); m[k] = '{}; a[1] = '{4, 5}; #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n11; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #300; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); if (m[k] == q) n = 1; if (a[1] != q) n += 2; #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n12; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #320; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); foreach (m[k][i]) n += m[k][i] * i; foreach (m[i, j]) n = n * 3 + i + j; #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n13; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #340; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); foreach (d[i]) n += d[i].size(); d[1].delete; n = d[1].size() * 4 + d.size(); #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n14; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #360; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); m[k][0] = 77; m[k][$] = 5; a[1][1]++; a[1][0] += 4; #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n15; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #380; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); n = m[k].pop_front() + a[1].pop_back(); #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n16; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #400; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); e.push_back(q); e.push_back(m[k]); n = e[1][2] + e.size(); e[0].push_back(3); q = e[0]; e.delete(0); n += e.size(); #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n31; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #420; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); m[7] = '{}; $display("%p %p %p", m[7], m[4], e); #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n32; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #440; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); $display("%p", m); $display("%p", d); $display("%p", a); #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n33; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #460; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); d[0] = '{}; d[1] = {}; $display("%p %0d", d[0], d[1].size()); e.push_back('{}); e.push_back('{1, 2}); e.push_back(a[1]); $display("%p %p", e[0], e[2]); #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n34; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #480; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); e.push_back('{5}); e.push_back({6}); e[0] = '{7}; m[k] = '{8}; q = '{}; $display("%p %p", e, q.size()); #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n35; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #500; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); a[2] = '{}; a[0] = {}; if (a[1] == '{3, 7}) n = 4; m[9] = {q, a[1]}; $display("%p", m[9]); #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module n36; int m[byte][$]; int q[$]; int a[3][$]; int d[][$]; int e[$][$]; byte k = -3; int n = 0; logic clk = 0; logic [31:0] r = 0; always @(posedge clk) r <= m[-3][$] + a[1].size(); initial begin #520; m[k].push_back(4); m[k].push_front(6); m[k].push_back(9); m[4].push_back(1); a[1].push_back(3); a[1].push_back(7); d = new[2]; d[1].push_back(5); d[1].push_back(2); q.push_back(8); q.push_back(1); q = e[0]; n = m[99].size() + m.num(); q = m[55]; $display("%p %0d %0d", q, n, m.exists(55)); #1 clk = 1; #1 $display("%0d %p %p %p %0d", r, m[k], a[1], q, n); end endmodule
module csharp_sequencevalues;
  k6 u_k6();
  k7 u_k7();
  p1 u_p1();
  p2 u_p2();
  w2 u_w2();
  n1 u_n1();
  n2 u_n2();
  n3 u_n3();
  n4 u_n4();
  n5 u_n5();
  n6 u_n6();
  n7 u_n7();
  n8 u_n8();
  n9 u_n9();
  n10 u_n10();
  n11 u_n11();
  n12 u_n12();
  n13 u_n13();
  n14 u_n14();
  n15 u_n15();
  n16 u_n16();
  n31 u_n31();
  n32 u_n32();
  n33 u_n33();
  n34 u_n34();
  n35 u_n35();
  n36 u_n36();
  initial #1000 $finish;
endmodule
