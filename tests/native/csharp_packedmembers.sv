// Patterns for packed arrays that are members of unpacked structures.
module csharp_packedmembers;
  typedef struct packed {logic [3:0] high; logic [3:0] low;} pair_t;
  typedef struct {logic [1:0][7:0] a; int b;} plain_t;
  typedef struct {logic [0:1][7:0] a; pair_t [1:0] pairs; logic [1:0][1:0][3:0] cube; logic [2:0] bits;} many_t;
  typedef struct {logic [1:0][7:0] a; string b;} text_t;
  typedef struct {plain_t inner; int c;} outer_t;
  localparam plain_t NAMED = '{a: '{1, 2}, b: 3};
  localparam plain_t PLACED = '{'{4, 5}, 6};
  localparam plain_t REPEATED = '{a: '{2{8'd7}}, b: 8};
  localparam plain_t SAME = '{a: '{default: 2}, b: 3};
  localparam plain_t KEYED = '{a: '{1: 4, 0: 2}, b: 3};
  localparam plain_t LIST[2] = '{'{a: '{1, 2}, b: 3}, '{'{3, 4}, 5}};
  localparam many_t MANY = '{a: '{0: 4, 1: 2}, pairs: '{'{1, 2}, '{low: 3, high: 4}}, cube: '{'{1, 2}, '{3, 4}}, bits: '{1, 0, 1}};
  localparam text_t TEXT = '{a: '{1, 2}, b: "hi"};
  localparam outer_t OUTER = '{inner: '{a: '{8, 9}, b: 1}, c: 3};
  localparam int PART = NAMED.a[1] * 16 + NAMED.a[0];
  logic [7:0] one = 1, two = 2;
  plain_t plain;
  text_t text;
  logic [PART - 1:0] sized = '1;
  initial begin
    $display("%p %p %p", NAMED, PLACED, REPEATED);
    $display("%p %p", SAME, KEYED);
    $display("%p", LIST);
    $display("%h %h %h %b", MANY.a, MANY.pairs, MANY.cube, MANY.bits);
    $display("%p %h", TEXT, TEXT.a);
    $display("%h %0d %0d", OUTER.inner.a, OUTER.inner.b, OUTER.c);
    $display("%0d %h", PART, sized);
    plain = '{a: '{one, two}, b: 3};
    text = '{a: '{two, one}, b: "yes"};
    $display("%p %p", plain, text);
    text = '{b: "no", a: '{default: two}};
    $display("%p", text);
    $finish;
  end
endmodule
