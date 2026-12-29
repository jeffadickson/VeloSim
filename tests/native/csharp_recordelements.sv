// An unpacked record keeps its field names whether its index is constant or evaluated at run time.
package p;
  typedef struct { bit [3:0] hi; bit [3:0] lo; } pair_t;
  localparam pair_t A[2] = '{'{1,2}, '{3,4}};
endpackage
module t;
  typedef struct { bit [64:0] data; bit valid; } wide_t;
  localparam p::pair_t A[2] = '{'{13,14}, '{15,0}};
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
  typedef struct packed { bit signed [7:0] value; bit tag_bit; } entry_t;
  localparam entry_t P[2][2] = '{'{'{-3,1},'{6,0}},'{'{9,0},'{-11,1}}};
  localparam int T[3:2][-1:1] = '{'{11,12,13},'{21,22,23}};
  localparam bit signed [7:0] C[2][2][2] = '{'{'{1,2},'{3,4}},'{'{5,6},'{7,-8}}};
  localparam int L[33][33] = '{default: '{default: 29}};
  int i = 1, j = 0;
  int startup = T[3-i][j];
  int first = P[i][i].value;
  int first_lo = M[i][j].lo;
  initial begin
    $display("constant %p %p", B[0], p::A[1]);
    $display("index %p %p", B[i], p::A[i]);
    $display("scope %p %p", A[i], p::A[i]);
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
    $display("startup %0d %0d %0d", startup, first, first_lo);
    $display("axes %0d %0d %0d", T[3-i][j-1], T[2+i][j+1], L[i][j]);
    $display("invalid %0d %0d %0d %0d", T[2][j+2], T[3][j-2], T[i+1][0], T[i+4][0]);
    $display("field %0d %0d %0d", P[i][j].value+1, P[i][j].tag_bit, M[i][j].lo);
    $display("once %p", M[i++][j++]);
    $display("next %0d %0d %0d %0d", i, j, C[i][j][i]+1, P[i][j].value+1);
    $display("bad record %p %p", B[i+1], M[i-1][j+1]);
    $finish;
  end
endmodule
