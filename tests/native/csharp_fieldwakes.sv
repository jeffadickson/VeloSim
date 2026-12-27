// A nonblocking store to a field, or behind a handle, wakes the logic that reads it, in the same time step.
interface bus; logic [7:0] d; logic [7:0] m[2]; endinterface
class C; int v = 0; int a[3]; string s = ""; static int st = 0; endclass
module t;
  typedef struct {int a; real r; string s; int q[2]; int u[$];} s_t; s_t s, sa[2], z; bus b(); virtual bus vb = b; C c = new, cc[2]; string str, strs[2]; event ev; C h;
  logic clk = 0; int k = 0, n = 0, hits[12];
  int w0, w1, w2, w3, w4, w5, w6, w7, w8, w9;
  always_comb w0 = s.a + 1; always_comb w1 = sa[1].a + s.q[1]; always_comb w2 = b.d + 1; always_comb w3 = c.v + 1; always_comb w4 = c.a[2]; always_comb w5 = str.len(); always_comb w6 = strs[1].len() + s.s.len(); always_comb w7 = h == null ? 1 : h.v; always_comb w8 = C::st; always_comb w9 = b.m[1];
  always @(w0) hits[0]++; always @(w1) hits[1]++; always @(w2) hits[2]++; always @(w3) hits[3]++; always @(w4) hits[4]++; always @(w5) hits[5]++; always @(w6) hits[6]++; always @(w7) hits[7]++; always @(w8) hits[8]++; always @(w9) hits[9]++;
  always @(posedge clk) begin k <= k + 1; case (k % 10) 0: s.a <= k + 1; 1: sa[1].a <= k; 2: vb.d <= 8'(k); 3: c.v <= k; 4: c.a[2] <= k; 5: str <= $sformatf("%0d", k * 1000); 6: strs[1] <= "abcd"; 7: h <= c; 8: C::st <= k; 9: vb.m[1] <= 8'(k); endcase
    if (k == 12) s.q[1] <= 5; if (k == 13) s <= z; if (k == 14) sa <= '{z, z}; if (k == 15) s.s <= "xyz"; end
  initial begin z = '{7, 7.5, "z", '{1, 2}, '{1}}; b.d = 0; b.m[1] = 0; 
    repeat (18) begin #5 clk = 1; #2 $display("%0d: %0d %0d %0d %0d %0d %0d %0d %0d %0d %0d %p", k, w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, hits); #3 clk = 0; end $finish; end
endmodule
