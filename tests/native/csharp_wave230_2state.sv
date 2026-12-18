`timescale 1s/1ms

logic [7:0] unit_v = 8'h5a;
function automatic int unit_inc(input int x);
  return x + 1;
endfunction

package p230;
  typedef struct {
    string a, b;
    struct {
      bit a, b;
    } has;
  } s_t;
  int pkg_v = 7;
endpackage

primitive udp_mux230(output y, input s, a, b);
  table
    0 0 ? : 0;
    0 1 ? : 1;
    1 ? 0 : 0;
    1 ? 1 : 1;
    ? 0 0 : 0;
    ? 1 1 : 1;
  endtable
endprimitive

interface ifc230;
  int x;
endinterface

class vif_holder230;
  virtual ifc230 v;
  function new(virtual ifc230 v_in);
    v = v_in;
  endfunction
endclass

module t;
  localparam W_A = 2 * 4;
  logic [W_A-1:0] w_arr_check;
  wire [2:0] net_arr [1:0] = '{3'd1, 3'd2};
  ifc230 i230();
  logic ga = 0, gb = 0, gen_en = 0;
  wire y_and, y_nand, y_or, y_nor, y_xor, y_xnor;
  wire y_buf0, y_buf1, y_not, y_bufif1, y_pu;
  logic us = 0, ua = 0, ub = 0;
  wire ym;

  and (y_and, ga, gb);
  nand (y_nand, ga, gb);
  or (y_or, ga, gb);
  nor (y_nor, ga, gb);
  xor (y_xor, ga, gb);
  xnor (y_xnor, ga, gb);
  buf (y_buf0, y_buf1, ga);
  not (y_not, gb);
  bufif1 (y_bufif1, ga, gen_en);
  pullup (y_pu);
  udp_mux230 u_mux(ym, us, ua, ub);

  initial begin
    p230::s_t stct;
    string msg;
    string pat;
    string tn;
    string p_pat;
    process p_arr[1];
    vif_holder230 vh;
    int pick;

    $printtimescale;
    tn = $typename(logic [7:0]);
    if (tn != "logic[7:0]") $stop;
    if ($bits(w_arr_check) !== 8) $stop;
    if (net_arr[0] !== 3'd2 || net_arr[1] !== 3'd1) $stop;
    p_arr[0] = process::self();
    p_pat = $sformatf("%p", p_arr[0]);
    if (p_pat == "" || p_pat == "null") $stop;
    wait (p_arr[0]);
    vh = new(i230);
    i230.x = 42;
    if (vh.v.x !== 42) $stop;
    if ($unit::unit_v !== 8'h5a) $stop;
    if ($unit::unit_inc(p230::pkg_v) !== 8) $stop;
    p230::pkg_v = 11;
    if (p230::pkg_v !== 11) $stop;

    stct.a = "hello";
    stct.b = "world";
    stct.has.a = 1'b1;
    stct.has.b = 1'b0;
    msg = $sformatf("%s, %s (%1b, %1b)", stct.a, stct.b, stct.has.a, stct.has.b);
    if (msg != "hello, world (1, 0)") $stop;
    pat = $sformatf("%p", stct);
    if (pat != "'{a:\"hello\", b:\"world\", has:'{a:'h1, b:'h0}}") $stop;

    unique case (2'd1)
      2'd0: pick = 10;
      2'd1: pick = 20;
      2'd2: pick = 30;
    endcase
    if (pick !== 20) $stop;

    ga = 1'b1;
    gb = 1'b0;
    gen_en = 1'b1;
    us = 1'b1;
    ua = 1'b0;
    ub = 1'b1;
    #1;
    if (y_and !== 1'b0 || y_nand !== 1'b1 || y_or !== 1'b1 || y_nor !== 1'b0) $stop;
    if (y_xor !== 1'b1 || y_xnor !== 1'b0) $stop;
    if (y_buf0 !== 1'b1 || y_buf1 !== 1'b1 || y_not !== 1'b1) $stop;
    if (y_bufif1 !== 1'b1 || y_pu !== 1'b1 || ym !== 1'b1) $stop;

    gen_en = 1'b0;
    gb = 1'b1;
    us = 1'b0;
    #1;
    if (y_and !== 1'b1 || y_nand !== 1'b0 || y_bufif1 !== 1'b0 || ym !== 1'b0) $stop;

    $write("WAVE230_2STATE_OK\n");
    $finish;
  end
endmodule
