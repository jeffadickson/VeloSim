// An unpacked record keeps its field names whether its index is constant or evaluated at run time.
package p;
  typedef struct { bit [3:0] hi; bit [3:0] lo; } pair_t;
  localparam pair_t A[2] = '{'{1,2}, '{3,4}};
endpackage
module t;
  typedef struct { bit [64:0] data; bit valid; } wide_t;
  localparam p::pair_t B[2] = '{'{5,6}, '{7,8}};
  localparam wide_t W[2] = '{'{1,0}, '{65'h10000000000000001,1}};
  localparam p::pair_t D[3:2] = '{'{5,6}, '{7,8}};
  localparam p::pair_t M[2][2] = '{'{'{5,6},'{7,8}},'{'{9,10},'{11,12}}};
  typedef enum bit [1:0] { RED, BLUE } color_t;
  typedef bit signed [7:0] delta_t;
  function automatic delta_t delta(input int j);
    return j ? delta_t'(-2) : delta_t'(-3);
  endfunction
  color_t color;
  int i = 1;
  initial begin
    $display("constant %p %p", B[0], p::A[1]);
    $display("index %p %p", B[i], p::A[i]);
    $display("wide %p", W[i]);
    $display("choice %p %p", i ? B[1] : B[0], i ? p::A[1] : p::A[0]);
    $display("nested %s", $sformatf("%p", i ? (i ? M[0][i] : B[0]) : D[3-i]));
    $display("array %p %p", D[3-i], M[i][i]);
    $display("folded %p", 1 ? B[0] : B[1]);
    color = i ? BLUE : RED;
    $display("enum %s %0d", color.name(), $bits(i ? BLUE : RED));
    $display("signed %0d %0d %s", delta(i) + 1, $bits(delta(i)), $typename(int'(delta(i))));
    i = 0;
    $display("other %p %p", i ? B[1] : B[0], i ? W[1] : W[0]);
    $display("changed %p %p", B[i], p::A[i]);
    $finish;
  end
endmodule
