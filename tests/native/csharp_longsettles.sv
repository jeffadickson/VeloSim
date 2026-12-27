// Limits that a design may pass: logic that settles after more than 32 passes, a chain of 50 forces, and a string in
// structures that are nested 20 levels deep.
module t;
  logic clk = 0, in = 0;
  logic [7:0] n = 1;
  logic [100:0] v, w;
  logic [7:0] rows [90];
  always #5 clk = ~clk;
  assign v = {v[99:0], in};
  function automatic logic [100:0] shifted(input logic [100:0] x, input logic i);
    return (x << 1) | 101'(i);
  endfunction
  assign w = shifted(w, in);
  always_comb begin
    for (int i = 0; i < 89; i++) rows[i] = shifted(101'(rows[i + 1]), in);
    rows[89] = n;
  end
  for (genvar g = 0; g < 50; g++) begin : c
    logic [7:0] from, to;
    assign to = from + 1;
  end
  initial force c[0].from = n;
  for (genvar g = 1; g < 50; g++) initial force c[g].from = c[g - 1].to;
  always @(posedge clk) begin in <= ~in; n <= n + 3; end

  typedef struct {int a; string text;} s0;
  typedef struct {s0 i; int x;} s1;
  typedef struct {s1 i; int x;} s2;
  typedef struct {s2 i; int x;} s3;
  typedef struct {s3 i; int x;} s4;
  typedef struct {s4 i; int x;} s5;
  typedef struct {s5 i; int x;} s6;
  typedef struct {s6 i; int x;} s7;
  typedef struct {s7 i; int x;} s8;
  typedef struct {s8 i; int x;} s9;
  typedef struct {s9 i; int x;} s10;
  typedef struct {s10 i; int x;} s11;
  typedef struct {s11 i; int x;} s12;
  typedef struct {s12 i; int x;} s13;
  typedef struct {s13 i; int x;} s14;
  typedef struct {s14 i; int x;} s15;
  typedef struct {s15 i; int x;} s16;
  typedef struct {s16 i; int x;} s17;
  typedef struct {s17 i; int x;} s18;
  typedef struct {s18 i; int x;} s19;
  s19 one, two;

  initial begin
    one.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.a = 9;
    one.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.text = "deep";
    two = one;
    $display("%0d %s %0d", two.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.a, two.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.text, one == two);
    one.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.i.text = "changed";
    $display("%0d %p", one == two, one);
    #12;
    repeat (4) begin
      $display("%h %h %0d %0d %0d", v, w, n, c[49].from, rows[0]);
      #10;
    end
    $finish;
  end
endmodule
