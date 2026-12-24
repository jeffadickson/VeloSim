`timescale 1s/1ms

package p230_4;
  logic [3:0] pv = 4'b10x1;
endpackage

primitive udp_and4(output y, input a, b);
  table
    0 ? : 0;
    ? 0 : 0;
    1 1 : 1;
    1 x : x;
    x 1 : x;
  endtable
endprimitive

module t;
  logic a = 1'b0, b = 1'b0, en = 1'b0;
  logic d0 = 1'bz, d1 = 1'bz;
  logic ow0 = 1'b0, ow1 = 1'b0;
  logic aw0 = 1'b1, aw1 = 1'b1;
  logic t0_in = 1'bz, t1_in = 1'bz;
  logic ua = 1'b0, ub = 1'b0;

  wire w_and, w_or, w_not, w_bif, w_nif;
  wire w_multi;
  wor w_wor;
  wand w_wand;
  tri0 w_tri0;
  tri1 w_tri1;
  tri1 w_tri1_open;
  wire w_udp;

  and (w_and, a, b);
  or (w_or, a, b);
  not (w_not, b);
  bufif1 (w_bif, a, en);
  notif0 (w_nif, a, en);

  assign w_multi = d0;
  assign w_multi = d1;
  assign w_wor = ow0;
  assign w_wor = ow1;
  assign w_wand = aw0;
  assign w_wand = aw1;
  assign w_tri0 = t0_in;
  assign w_tri1 = t1_in;

  udp_and4 u0(w_udp, ua, ub);

  initial begin
    int pick;
    $printtimescale;
    $info("wave230 4-state info");
    $warning("wave230 4-state warn");
    if (p230_4::pv !== 4'b10x1) $stop;

    unique case (2'b10)
      2'b00: pick = 1;
      2'b10: pick = 2;
      default: pick = 3;
    endcase
    if (pick !== 2) $stop;

    #1;
    if (w_tri0 !== 1'b0 || w_tri1 !== 1'b1 || w_tri1_open !== 1'b1) $stop;
    if (w_bif !== 1'bz || w_nif !== 1'b1) $stop;

    a = 1'b1; b = 1'b1; en = 1'b1;
    d0 = 1'bz; d1 = 1'b1;
    ow0 = 1'b0; ow1 = 1'b1;
    aw0 = 1'b1; aw1 = 1'b0;
    t0_in = 1'b1; t1_in = 1'b0;
    ua = 1'b1; ub = 1'bx;
    #1;
    if (w_and !== 1'b1 || w_or !== 1'b1 || w_not !== 1'b0) $stop;
    if (w_bif !== 1'b1 || w_nif !== 1'bz) $stop;
    if (w_multi !== 1'b1 || w_wor !== 1'b1 || w_wand !== 1'b0) $stop;
    if (w_tri0 !== 1'b1 || w_tri1 !== 1'b0 || w_udp !== 1'bx) $stop;

    d0 = 1'b0; d1 = 1'b1;
    ua = 1'b0; ub = 1'bz;
    #1;
    if (w_multi !== 1'bx || w_udp !== 1'b0) $stop;

    $write("WAVE230_4STATE_OK\n");
    $finish;
  end
endmodule
