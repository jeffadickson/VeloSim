// Strings and reals in a four-state model, and what converts between them and packed values.
module sub; 
  parameter int BAR = 9; parameter real RP = 2.5; parameter [7:0] XP = 8'b1x0z_0101;
  function automatic int twice(input int a); return a * 2; endfunction
  function int bad(input logic [3:0] a); return a; endfunction
endmodule
module mixed;
  sub foo();
  typedef enum logic [1:0] {RED, GREEN=2, BLUE=3} col_t;
  typedef enum bit [1:0] {A, B, C} abc_t;
  col_t c; abc_t e; string s, u; real r, q; logic [7:0] v; logic [3:0] n; int i, seed; logic [99:0] w; shortreal sr;
  logic [31:0] rnd; logic [31:0] arr [3];
  function automatic string name_of(input int k, input string pre);
    string t; t = $sformatf("%s%0d", pre, k); return t;
  endfunction
  function automatic real half(input real x); real y; y = x / 2.0; return y; endfunction
  initial begin
    $display("[%s]", c.name());
    c = GREEN; e = B; $display("%s %s", c.name(), "C");
    v = 8'b1x0z0101; s = $sformatf("%b %h %d|%0d", v, v, v, 5); $display("%s", s);
    u = "Hello"; $display("%0d %s %s %s", u.len(), u.toupper(), u.tolower(), u.substr(1,3));
    n = u.len(); $display("%0d %b", n, u == "Hello"); i = u[1]; $display("%c %0d", i, u.getc(0));
    if (u != "hello" && u < "Z") $display("cmp ok");
    s = {u, ", ", name_of(7, "n"), {2{"xy"}}}; $display("%s", s);
    r = half(5); q = -r; $display("%f %f %0.2f %e", r, q, half(r), r);
    i = r; $display("%0d %0d %0d", i, int'(2.5), $rtoi(-2.7));
    v = 200; r = v; $display("%f", r); r = 8'bx; $display("%f", r);
    w = 100'd12345678901234567890123; r = w; $display("%f", r); w = 1.0e25; $display("%0d", w);
    $display("%b %b %b", r > 1.0, 1.5 == r, !r);
    if (r) $display("true");
    rnd = $random; $display("%b", ^rnd === 1'bx); rnd = $urandom_range(5, 5); $display("%0d", rnd);
    $display("%0d %b", foo.BAR, foo.XP); $display("%0d", foo.twice(4)); $display("%0d", foo.bad(4'b1x00));
   
    sr = 0.1; $display("%f %h", sr, $realtobits(1.0)); r = $bitstoreal(64'h4000000000000000); $display("%f", r);
    r = $itor(3) + $sqrt(16.0) + $floor(2.7); $display("%f %s", r, "lit");
    r += 1; r++; $display("%g", r); 
    s = "12"; $display("%0d %0d", s.atoi() + 1, s.atohex());
    
  end
endmodule

module arrays;
  string sa [3]; string sb [1:0] = '{"one", "two"}; real ra [2:0]; real rb [2] = '{1.5, 2}; logic [1:0] ix; int arr2 [2] = '{4'b1x00, 7};
  typedef enum logic [1:0] {RED, GREEN=2, BLUE=3} col_t; col_t c, cc [2];
  typedef struct { logic [3:0] a; real r; } rec_t; rec_t rc;
  string s; real r; logic [103:0] w; logic [31:0] k; logic clk = 0; real q; string sq;
  real cr; always_comb cr = r * 2.0;
  string cs; always_comb cs = {s, "!"};
  function automatic real sum(input real a, input int b); return a + b; endfunction
  initial begin
   
    sa[0] = "zero"; sa[2] = {sb[0], sb[1]}; $display("[%s] [%s] [%s]", sa[0], sa[1], sa[2]);
    ix = 2'bx; $display("[%s]", sa[ix]); sa[ix] = "lost"; $display("[%s]", sa[0]);
    ra[1] = 3; ra[2] = rb[0] + rb[1]; $display("%f %f %f", ra[0], ra[1], ra[2]);
    $display("%0d %0d", arr2[0], arr2[1]);
    c = GREEN; $display("%p", c); s = $sformatf("%p", c); $display("%s", s); 
    cc[1] = BLUE; $display("%p %0d", cc[1], cc[1]);
    rc.r = 2.25; rc.a = 4'bx01; r = rc.r; $display("%f %b %f", rc.r, rc.a, r);
    s = "runcate medium"; 
    $display("%b", r inside {[2.0:2.5]}); $display("%b %b", s inside {"a", "runcate medium"}, s inside {"b"});
    k = 5; $display("%f", sum(1.5, k)); k = 'x; $display("%f", sum(1.5, k));
    q <= 4.5; sq <= "nba"; 
  end
  always @(q) begin $display("q %f %s", q, sq); $display("%f %s", cr, cs); end
endmodule

module csharp_plaintypes_4state(input clk);
  mixed a();
  arrays b();
  always @(posedge clk) $finish;
endmodule
