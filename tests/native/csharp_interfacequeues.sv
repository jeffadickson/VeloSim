// Queues, maps and arrays of virtual interfaces, and elements as conditions.
interface bh; logic [15:0] d; endinterface
class ch; virtual bh a[3]; virtual bh q[$]; endclass
module t; bh i(); virtual bh a[5], q[$], m[int]; ch c = new; int n; initial begin a[2] = i; a[4] = i;
 foreach (a[k]) if (a[k]) n += k; $display("%0d", n); foreach (a[k]) $write("%0d", a[k] ? 1 : 0); $display;
 q.push_back(i); q.push_back(null); $display("%b %b %b", q[0] ? 1'b1 : 1'b0, q[1] ? 1'b1 : 1'b0, !a[0] && a[2]);
 m[3] = i; m[4] = null; if (m[3]) $display("set"); if (!m[4]) $display("null"); c.a[1] = i; c.q.push_back(i);
 $display("%b %b %b", c.a[0] ? 1'b1 : 1'b0, c.a[1] ? 1'b1 : 1'b0, c.q[0] ? 1'b1 : 1'b0); q.push_front(a[4]); q.insert(1, a[0]); $write("%0d:", q.size()); foreach (q[k]) $write(" %0d", q[k] ? 1 : 0); $display; q[0].d = 77; $display("%0d", i.d); while (a[2]) a[2] = null; $display("%b", a[2] == null); $finish; end endmodule
