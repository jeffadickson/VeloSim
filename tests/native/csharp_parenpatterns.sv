// A pattern in parentheses takes its type from its surroundings, as it does without them (IEEE 1800-2023 10.9).
module t;
  typedef struct packed {logic [7:0] a; logic [3:0] b; logic [3:0] c;} s_t;
  typedef struct {int a; logic [3:0] b;} u_t;
  logic [15:0] v = 16'h1234; logic [3:0][7:0] p; logic [7:0] u [2]; int q [$]; u_t us; s_t s, w, n; wire s_t c = ('{a:v, b:v, c:1'b1});
  s_t i1 = ('{a:v, b:v, c:1'b1}); localparam s_t K = ('{a:16'h1234, b:16'h1234, c:1'b1}); s_t a2;
  assign a2 = ('{a:v, b:v, c:1'b1});
  function s_t f(s_t x); return ('{a:x.a + 1, b:v, c:1'b1}); endfunction
  class C; s_t m = ('{a:16'h1234, b:4'h2, c:1'b1}); endclass
  typedef logic [7:0] row_t [2]; row_t r; int m [string]; logic clk = 0; s_t d1, d2;
  below h(.i(('{a:v, b:v, c:1'b1})));
  default clocking cb @(posedge clk); output #1 d1, d2; endclocking
  C o;
  initial begin
    #1 s = ('{a:v, b:v, c:1'b1}); $display("%h %h %h %h", s, c, i1, K); $display("%h", a2);
    s = (('{a:v, b:v, c:1'b1})); $display("%h", s);
    s = v[0] ? ('{a:v, b:v, c:1'b1}) : ('{default:v}); $display("%h", s);
    s = (v[2] ? '{a:v, b:v, c:1'b1} : '{default:v}); $display("%h", s);
    s = f(('{a:v, b:v, c:1'b1})); $display("%h", s);
    p = ('{0:v, default:8'h7}); $display("%h", p);
    u = ('{v, 1'b1}); $display("%p", u);
    us = ('{a:3, b:v}); $display("%p", us);
    q = ('{1, v, 3}); $display("%p", q);
    n <= ('{a:v, b:v, c:1'b1}); #1 $display("%h", n);
    s = s_t'(('{a:v, b:v, c:1'b1})); $display("%h", s);
    s.a = 1; if (s == s_t'{a:1, b:4, c:1}) $display("eq");
    n = '{a:8'h1, default:('0)}; $display("%h", n);
    u = '{default:('1)}; $display("%p", u);
    o = new; $display("%h", o.m);
    r = (row_t'{v, 1'b1}); $display("%p", r);
    m = ('{"a":1, "b":v}); $display("%p", m);
    #1 cb.d1 <= ('{a:v, b:v, c:1'b1}); cb.d2 <= ##1 ('{a:v, b:v, c:1'b1});
    repeat (3) #5 clk = ~clk;
    #2 $display("%h %h", d1, d2);
    #1 $finish;
  end
endmodule
module below(input struct packed {logic [7:0] a; logic [3:0] b; logic [3:0] c;} i); initial #1 $display("port %h", i); endmodule
