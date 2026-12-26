// Arrays as arguments and local variables, `case inside` and the steps of enumerations in a four-state model.
module csharp_arrayarguments_4state(input clk);
  reg [7:0] n = 0;
  typedef reg [7:0] row_t [0:3];
  typedef reg [7:0] rev_t [3:0];
  typedef enum logic [1:0] {A = 1, B = 3, C = 2} e_t;
  row_t m; rev_t r; reg [7:0] big [0:1][0:3]; e_t e; reg [15:0] tot;
  function automatic [15:0] sum(input row_t v, input [7:0] k); reg [15:0] s; s = k; for (int i = 0; i < 4; i++) s = s + v[i]; v[0] = 0; return s; endfunction
  task automatic fill(output rev_t o, input [7:0] v); for (int i = 0; i < 3; i++) o[i] = v + i; endtask
  task stay(output row_t o, inout row_t x, input [1:0] at); o[at] = n; x[at] = x[at] ^ 8'hff; endtask
  function automatic [7:0] f(input [7:0] v); reg [7:0] a [0:3]; if (v[0]) a[1] = v; return a[1]; endfunction
  function automatic [7:0] rec(input row_t v, input [2:0] d); row_t w = '{v[3], v[0], v[1], v[2]}; if (d == 0) return v[0]; return rec(w, d - 1); endfunction
  function automatic real avg(input real x [2]); return (x[0] + x[1]) / 2; endfunction
  real rr [2] = '{1.5, 2.5};
  function automatic void show(input string t); $display("%s", t); endfunction
  always @(posedge clk) begin
    n <= n + 1; if (n == 9) $finish;
    fill(r, n); if (n == 3) fill(big[1], 8'hx1); fill(m, n + 100);
    $display("%0d f=%b sum=%0d %0d rec=%0d", n, f(n), sum(m, 1), sum('{1, 2, 3, n}, 0), rec(m, n[2:0]));
    if (n > 1) stay(big[n[0]], m, n[1:0]);
    $display("%p %h %h %h %h", r[0], big[0][0], big[0][3], big[1][1], big[1][2]);
    $display("%h %h %h %h sum=%h", m[0], m[1], m[2], m[3], sum(big[0], 0));
    case (n) inside 1, 3: show("odd"); [4:6]: show("mid"); 8'b0000_1??0: show("wild"); 8'hx: ; default: show("none"); endcase
    case ({n[1], 1'bx}) inside 2'b1?: show("one"); 2'b00: show("zero"); default: show("else"); endcase
    if (n == 0) $display("%b %b", e.next, e.prev(2)); else e = e.next; if (n == 2) e = A; $display("%b %s", e, e.name());
    rr[n[0]] = n; $display("%f", avg(rr));
    begin automatic reg [3:0] q [2]; automatic row_t z = m; automatic row_t y = '{default: 8'h1z}; if (n[1]) q[0] = n; z[1] = 0; $display("%b %h %h", q[0], z[3], y[2]); end
  end
  wire [15:0] tw = sum(m, n); always_comb tot = sum(big[1], tw);
  always @(negedge clk) $display("tw=%h tot=%h", tw, tot);
endmodule
