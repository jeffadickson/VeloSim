// Constant arrays of numbers read as a whole: text, comparisons, methods, copies and foreach with omitted indexes.
package pk; typedef enum logic [1:0] {RED, GREEN, BLUE} col_t; typedef struct packed {logic [3:0] a; logic [7:0] b;} pr_t; localparam col_t C[3] = '{BLUE, RED, GREEN}; localparam int T[2][3] = '{'{1,2,3},'{4,5,6}}; endpackage
module sub #(parameter int A[4] = '{1,2,3,4}, parameter int ID = 0) (); int q[$]; initial #(ID) begin $display("%0d %p %0d %p", ID, A, A.sum(), A.find with (item > 2)); foreach (A[i]) q.push_back(A[i]); $display("%p %0d", q, A.max()); $display("%0d", q.sum()); end endmodule
module t; import pk::*;
  localparam pr_t P[1:0] = '{'{1, 2}, '{3, 4}}; localparam logic [99:0] W[2] = '{100'h123456789abcdef0123, '1}; localparam byte signed B[-1:1] = '{-1, 5, -7}; localparam int L[3] = '{7, 8, 9};
  int v[3], d[], qi[$], i; col_t cv; int m[2][3];
  sub #(.ID(10)) s0(); sub #(.A('{9, 8, 7, 6}), .ID(20)) s1();
  for (genvar g = 0; g < 2; g++) begin : gen localparam int G[2] = '{g, g * 10 + 1}; initial #(30 + g) $display("%p %0d", G, G.sum()); end
  function automatic int f(int x); return L.sum() with (item * x); endfunction
  function automatic int has(int x); if (x inside {L}) return 1; return 0; endfunction
  initial begin #50; v = '{7, 8, 9}; i = 1;
    $display("%p %p %p %p", C, T, L, B); $display("%p", P); $display("%p", T[1]); $display("%s %s", C[i].name(), C[0].name()); cv = C[2]; $display("%s", cv.name());
    $display("%0d %0d %0d %0d", v == L, v != L, L == v, T[0] == T[1]); v[1] = 0; $display("%0d %0d", v == L, L != v);
    $display("%0d %0d %0d", L.sum(), B.sum() with (int'(item)), T[i].sum()); $display("%p %p", L.max(), L.min()); $display("%p", L.find_index(x) with (x > 7));
    $display("%0d %0d", f(2), has(8) * 10 + has(1)); m = T; $display("%p", m); v = T[i]; $display("%p", v);
    foreach (T[a,]) $display("row %0d", a); foreach (T[,b]) $write("%0d ", b); $display; foreach (T[a,b]) $write("%0d ", T[a][b]); $display; $display("%h %0d %0d", W[i], $size(T), $size(T, 2)); $display("%p", pk::C);
    $display("%h", {>>{L}}); $display("%0d", $bits(T)); $display("%p", i ? L : v); $display("%p %p %s", C[0], pk::C[1], "x"); $display("%p", i == 0 ? L : v); $finish; end
endmodule
