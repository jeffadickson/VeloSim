// Derive the type inside the specialization before exporting it to
// a module. A local name in the caller must not shadow the class alias.
class schema #(parameter int W=2, localparam type T=logic [W-1:0]);
  typedef struct packed {T lo, hi;} pair_t;
endclass
class channel #(parameter int W=1);
  typedef logic [W-1:0] tag_t;
endclass
typedef struct packed { channel#(1)::tag_t bit0; channel#(9)::tag_t data; } frame_t;
module check_pair #(parameter type A=logic, parameter int E=1);
  initial if ($bits(A)!=E) $stop;
endmodule
module t;
  typedef bit T;
  typedef schema#(7) s7;
  typedef s7::pair_t pair7;
  typedef schema#(3)::pair_t pair3;
  channel#(16)::tag_t tag;
  check_pair #(schema#(3)::pair_t,6) a();
  check_pair #(.A(s7::pair_t),.E(14)) b();
  check_pair #(pair7,14) c();
  initial begin
    #1;
    if ($bits(pair7)!=14 || $bits(pair3)!=6 || $bits(tag)!=16) $stop;
    if ($bits(frame_t)!=10 || $bits(T)!=1) $stop;
    $display("CLASS_SCHEMA_OK");
    $finish;
  end
endmodule
