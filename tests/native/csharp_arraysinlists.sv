// Fixed arrays as items of a list that makes a queue or a dynamic array (IEEE 1800-2023 10.10).
module t; int L[3] = '{7,8,9}, A[2:0] = '{1,2,3}, M[2][1:0] = '{'{1,2},'{3,4}}; int q[$], r[$], d[] = '{4,5}, i = 1; localparam int C[2] = '{30,31}; localparam int CC[2][2] = '{'{1,2},'{3,4}};
 string S[2] = '{"a","b"}, sq[$]; real R[1:0] = '{1.5,2}, rq[$]; logic [99:0] W[2] = '{100'h5, '1}, wq[$]; byte B[3] = '{1,-2,3}, bq[$]; typedef struct {int a; string s;} rec; rec T[2] = '{'{1,"x"},'{2,"y"}}, tq[$];
 class k; int v; int f[2]; function new(int x); v = x; f = '{x, x + 1}; endfunction endclass k O[2], oq[$]; k one;
 function automatic int total(int F[3]); int z[$]; z = {F, 100, F}; return z.sum(); endfunction
 initial begin q = {1, L}; $display("%p", q); q = {q, d, q, A}; $display("%p", q); r = {L, q[0:1]}; $display("%p", r); q = {r, M[i], M[0]}; $display("%p", q); q = {C, q[0], CC[i]}; $display("%p", q); d = {A, d}; $display("%p", d);
 sq = {sq, S, "c"}; $display("%p", sq); rq = {R, 2.5, rq}; $display("%p", rq); wq = {W, 100'd7}; $display("%p", wq); bq = {bq, B}; $display("%p", bq); tq = {tq, T, T[0]}; foreach (tq[j]) $write("%0d%s ", tq[j].a, tq[j].s); $display;
 foreach (O[j]) O[j] = new(j + 5); oq = {O, oq}; $display("%0d %0d", oq.size(), oq[1].v); one = O[1]; q = {one.f, 1}; $display("%p", q); $display("%0d", total(L)); $finish; end endmodule
