// Events in objects, arrays and interfaces, jumps out of blocks that something disables, and item.index in reductions.
class c; event done; event l[2]; task w; wait (done.triggered); $display("m %0t", $time); wait (l[1].triggered); $display("l %0t", $time); endtask endclass
interface i; event e; endinterface
module t; c o = new; event e[3]; i u(); virtual i v = u; int n = 0, k = 0; string log;
 initial begin wait (o.done.triggered); $display("o %0t %b", $time, o.done.triggered); end initial #0 o.w();
 initial begin wait (e[2].triggered); #1 $display("e %0t %b", $time, e[n + 2].triggered); wait (u.e.triggered); $display("u %0t", $time); end
 initial begin wait (v.e.triggered); #1 $display("v %0t", $time); end
 always @(e[2]) k++; always @(o.l[1]) k += 10; always @(u.e) k += 100; always @(o.done) k += 1000;
 task automatic w(int how); for (int i = 0; i < 4; i++) begin : a #1; if (how == 1) disable a; if (how == 2 && i == 1) return;
   while (1) begin : z #1; if (how == 3) return; if (how == 4 && n % 3 != 2) begin n++; disable z; end break; end n++; end $display("end %0d", how); endtask
 int x[5] = '{4, 1, 3, 2, 9}, q[$] = '{5, 3, 9, 1}, d[5:2] = '{1, 2, 3, 4}, s[-2:1] = '{1, 1, 1, 1};
 initial begin #1 -> o.done; #2 -> e[2]; #2 -> u.e; #2 -> o.l[1]; #2 -> e[2]; #2 $display("%0d", k);
  for (int i = 0; i < 4; i++) begin : b #1; if (n[0]) disable b; if (i == 2) break; n += 3; $display("b %0d %0d", i, n); end
  for (int i = 0; i < 5; i++) begin : f if (i == 1) continue; if (i == 2) disable f; if (i == 4) break; $display("f %0d", i); #1; end
  n = 0; while (1) begin : g n++; fork #1; join if (n == 2) disable g; if (n > 4) break; $display("g %0d", n); end
  begin : h repeat (5) begin : j #1; if (n == 6) disable j; if (n == 9) break; n++; $display("j %0d", n); end end
  do begin : m n--; #1; if (n == 3) continue; if (n == 2) disable m; if (n == 0) break; $display("m %0d", n); end while (n > -3);
  for (int how = 0; how < 6; how++) begin w(how); $display("%0d %0d %0t", how, n, $time); end
  $display("%0d %0d %0d %0d", x.sum() with (item.index), q.sum() with (item.index), d.sum() with (item.index), s.sum() with (item.index));
  $display("%0d %0d %0d", d.or() with (item.index), s.or() with (item.index - 1), x.and() with (item.index | 4)); $finish; end
endmodule
