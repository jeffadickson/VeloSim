// An unpacked record keeps its field names whether its index is constant or evaluated at run time.
package p;
  typedef struct { bit [3:0] hi; bit [3:0] lo; } pair_t;
  localparam pair_t A[2] = '{'{1,2}, '{3,4}};
endpackage
module t;
  typedef struct { bit [64:0] data; bit valid; } wide_t;
  localparam p::pair_t B[2] = '{'{5,6}, '{7,8}};
  localparam wide_t W[2] = '{'{1,0}, '{65'h10000000000000001,1}};
  int i = 1;
  initial begin
    $display("constant %p %p", B[0], p::A[1]);
    $display("index %p %p", B[i], p::A[i]);
    $display("wide %p", W[i]);
    i = 0;
    $display("changed %p %p", B[i], p::A[i]);
    $finish;
  end
endmodule
