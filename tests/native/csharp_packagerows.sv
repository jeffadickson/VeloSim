// Fixed arrays in lists for queues, arrays of packages with several dimensions, choices between arrays and names of constant enumerations.
package pk; int T[2][3] = '{'{1,2,3},'{4,5,6}}; int U[2][2][2] = '{'{'{1,2},'{3,4}},'{'{5,6},'{7,8}}}; localparam int K[2][3] = '{'{7,8,9},'{4,5,6}}; class c; int v = 4; function int get(); return v; endfunction endclass c O[2]; string S[2][2] = '{'{"a","b"},'{"c","d"}};
 typedef enum {R,G,B} col; localparam col P1 = G; localparam col PC[3] = '{B, R, G}; endpackage
module t; int q[$], r[$], i = 1, a[3] = '{7,8,9}, b[3] = '{1,2,3}; typedef enum {X,Y} e; localparam e D[2] = '{Y, X}; string s; localparam e E = Y;
 initial begin $display("%0d %0d %0d", pk::T[1].sum(), pk::T[i].sum() with (item * 2), pk::K[0].sum()); q = pk::T[i].find with (item > 4); $display("%p", q); q = pk::K[1].find_index with (item > 4); $display("%p", q);
 pk::T[1][2] = 60; pk::T[0] = pk::T[i]; pk::T[i][0]++; $display("%p %0d %0d", pk::T, pk::T[i][0], pk::T[0][i+1]); $display("%p %0d %p", pk::U[1], pk::U[i][0][1], pk::U[0][i]); pk::U[1][0] = '{50,60}; $display("%p", pk::U);
 pk::O[1] = new; pk::O[1].v = 9; $display("%0d %0d", pk::O[1].get(), pk::O[i].v); $display("%s %p", pk::S[i][0], pk::S[1]); q = {pk::T[0], pk::K[i], 1}; $display("%p", q);
 $display("%p %p", i ? a : b, !i ? a : b); $display("%p %p %s", D[0], pk::PC[0], D[1]); $display("%p %p", D[i], pk::PC[i]); s = $sformatf("%p %p %p %p", pk::PC[2], E, pk::R, pk::P1); $display("%s", s); $finish; end endmodule
