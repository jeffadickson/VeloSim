// std::randomize with any constraint, and constraints on values wider than 64 bits.
module t;
  typedef enum logic [2:0] {A = 1, B = 3, C = 6} e_t;
  typedef struct packed {e_t e; logic [79:0] v; logic [3:0] n;} s_t;
  class wide;
    rand bit [69:0] a, b; rand bit signed [99:0] c; rand s_t s; rand bit [129:0] list[3]; rand bit [7:0] few;
    constraint order { a > b; b >= 70'h3f_0000_0000_0000_0000; }
    constraint sign { c inside {[-100'sd5:-100'sd2]}; }
    constraint parts { s.v[79:72] == 8'ha5; s.n == few[3:0]; $countones(few) == 3; }
    constraint rows { foreach (list[i]) list[i][129:120] == i + 1; }
  endclass
  wide w = new; int bad = 0, seen = 0; bit [7:0] arr[4]; bit [7:0] q[$]; int lim = 40;
  initial begin
    for (int i = 0; i < 40; i++) begin
      automatic bit [7:0] x = 0; automatic int y = 7; automatic e_t e = A; automatic bit [89:0] z = 0; automatic bit signed [3:0] n = 0;
      if (w.randomize() != 1) bad |= 1;
      if (!(w.a > w.b && w.b >= 70'h3f_0000_0000_0000_0000)) bad |= 2;
      if (!(w.c >= -5 && w.c <= -2)) bad |= 4;
      if (w.s.v[79:72] != 8'ha5 || w.s.n != w.few[3:0] || $countones(w.few) != 3 || !(w.s.e inside {A, B, C})) bad |= 8;
      foreach (w.list[k]) if (w.list[k][129:120] != k + 1) bad |= 16;
      if (w.randomize() with { a[3:0] == 4'h9; s.e != B; } != 1 || w.a[3:0] != 9 || w.s.e == B) bad |= 32;
      if (w.randomize(few) with { few < 250; } != 1 || w.few >= 250 || w.few[3:0] != w.s.n) bad |= 64;
      if (std::randomize(x, y) with { x[1:0] == 2; y dist {5 := 1, [10:12] :/ 3}; (x > 100) -> y == 5; } != 1) bad |= 128;
      if (x[1:0] != 2 || !(y inside {5, [10:12]}) || x > 100 && y != 5) bad |= 256;
      if (std::randomize(e, z) with { e != A; z[89:60] == 30'h12345 + e; solve e before z; } != 1 || !(e inside {B, C}) || z[89:60] != 30'h12345 + e) bad |= 512;
      seen |= 1 << e;
      if (std::randomize(n) with { n < 0; n * n == 9; } != 1 || n != -3) bad |= 1024;
      if (std::randomize(arr) with { foreach (arr[k]) arr[k] inside {[k * 10 : lim]}; unique {arr}; } != 1) bad |= 2048;
      foreach (arr[k]) if (arr[k] < k * 10 || arr[k] > lim) bad |= 4096;
      if (std::randomize(q) with { q.size() == 3; q[0] < q[1]; q[1] < q[2]; } != 1 || q.size() != 3 || q[0] >= q[1] || q[1] >= q[2]) bad |= 8192;
      x = 99; y = 77;
      if (std::randomize(x, y) with { x < 5; x > 5; y == 1; } != 0 || x != 99 || y != 77) bad |= 16384;
      if (std::randomize(z) != 1 || std::randomize(e) != 1 || !(e inside {A, B, C})) bad |= 32768;
    end
    if (seen != 'h48) bad |= 65536;
    $display("bad %0h", bad); $finish;
  end
endmodule
