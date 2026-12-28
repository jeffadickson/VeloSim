// A pattern that is compared has the widths of its members, whatever the sizes of its items (IEEE 1800-2023 10.9).
module t;
  typedef struct packed {logic [7:0] a; logic [3:0] b; logic [3:0] c;} s_t;
  typedef struct packed {s_t x; logic signed [7:0] y;} n_t;
  typedef struct {logic [7:0] a; int b;} u_t; typedef logic [7:0] row_t [3]; typedef logic [3:0][3:0] v_t;
  s_t s = 16'h0141, sa [2] = '{16'h0141, 16'h0232}; n_t n; u_t u = '{8'h41, -1}; row_t r = '{1, 2, 8'h41}; v_t p = 16'h1234;
  logic [15:0] v = 16'hff41; int i = 1;
  initial begin
    #1 $display("%b %b %b", s == s_t'{a:1, b:4, c:1}, s != s_t'{a:1, b:4, c:1}, s_t'{a:1, b:4, c:1} === s);
    $display("%b %b %b", s == s_t'{a:i, b:4, c:v}, s_t'{a:i, b:4, c:v} == s, s == s_t'{i, 4, v});
    $display("%b %b", s == s_t'{c:1, a:1, default:4}, s == (s_t'{a:v, b:4, c:1}));
    n = '{x:s, y:-2}; $display("%b %b", n == n_t'{x:s, y:-2}, n == n_t'{x:'{a:i, b:4, c:v}, y:-i - 1});
    $display("%b %b", s_t'{a:1, b:4, c:v} == s_t'{a:i, b:'h14, c:1}, s_t'{a:1, b:4, c:1} == 16'h0141);
    $display("%b %b", r == row_t'{1, 2, v}, r != row_t'{i, 2, v});
    $display("%b %b", sa == '{'{a:1, b:4, c:v}, '{a:2, b:3, c:2}}, sa == '{s_t'{1, 4, v}, s_t'{i + 1, 3, 2}});
    $display("%b %b", p == v_t'{1, 2, 3, 4}, p == v_t'{i, 2, 3, v[3:0] + 3});
    if (s == s_t'{a:1, b:4, c:1}) $display("equal");
    assert (s_t'{a:1, b:4, c:v} == s) else $display("assertion");
    $finish;
  end
endmodule
