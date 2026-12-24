// Declaration defaults bind to each specialization. The compatibility
// path preserves them for omitted members of a named record constant.
module cell_test #(parameter int K=3) ();
  typedef struct {
    bit [5:0] code = K;
    bit [93:0] mask = '1;
    bit [7:0] data;
  } cfg_t;
  cfg_t live;
  localparam cfg_t P = '{data:8'hc5};
  localparam cfg_t Q = '{data:8'h7a, default:0};
  initial begin
    if (live.code!=K || live.mask!=~94'b0 || live.data!=0) $stop;
    if (P.code!=K || P.mask!=~94'b0 || P.data!=8'hc5) $stop;
    if (Q.code!=0 || Q.mask!=0 || Q.data!=8'h7a) $stop;
    live.mask=1;
    if (live.code!=K || live.mask!=1 || P.mask!=~94'b0) $stop;
  end
endmodule
module t;
  cell_test #(5) a();
  cell_test #(19) b();
  initial begin #1; $display("RECORD_INIT_OK"); $finish; end
endmodule
