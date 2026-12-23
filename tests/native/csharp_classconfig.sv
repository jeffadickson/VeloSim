// The two packed constants have the same low 64 bits. Caching only
// the scalar projection would collapse the two layouts.
package specs;
  typedef struct packed {int unsigned lanes; longint unsigned userbits;} cfg_t;
endpackage
virtual class packet #(parameter specs::cfg_t C);
  typedef struct packed {
    logic [$clog2(C.lanes)-1:0] tag;
    logic [C.userbits-1:0] data;
  } value_t;
endclass
module t;
  localparam specs::cfg_t A='{lanes:4,userbits:5};
  localparam specs::cfg_t B='{lanes:64,userbits:5};
  typedef packet#(A)::value_t small_t;
  typedef packet#(.C(B))::value_t large_t;
  small_t s;
  large_t l;
  initial begin
    if ($bits(s)!=7 || $bits(l)!=11) $stop;
    s='1;
    l='1;
    if (s.tag!=3 || l.tag!=63 || l.data!=31) $stop;
    $display("CLASS_CONFIG_OK");
    $finish;
  end
endmodule
