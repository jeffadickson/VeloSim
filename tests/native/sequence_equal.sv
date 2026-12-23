// Compare lengths, order, string contents and class identity independently.
class Item;
  int x;
endclass
module t;
  int a[$], b[$], d[], e[];
  int i, j, x;
  string s[$], u[$];
  Item p, r;
  Item h[$], k[$];
  initial begin
    if (a != b || d !== e) $stop;
    a = {1,2};
    b = {1};
    if (a == b || a === b) $stop;
    d = {a};
    e = {2,1};
    if (d == e || d !== a) $stop;
    s = {"ab","c"};
    u = {"a","bc"};
    if (s == u) $stop;
    u = s;
    if (s !== u) $stop;
    p = new;
    r = new;
    h = {p};
    k = {r};
    if (h == k) $stop;
    k = {p};
    if (h != k) $stop;
    x = 2238;
    for (i=0; i<64; i++) begin
      a = {};
      for (j=0; j<i%9; j++) begin
        x = (109*x + 89) & 65535;
        a.push_back(x);
      end
      b = a;
      if (b != a || b !== a) $stop;
      if (b.size()) b[0] = b[0] ^ 1;
      else b.push_back(0);
      if (b == a || b === a) $stop;
    end
    $display("compared %0d",i);
    $finish;
  end
endmodule
