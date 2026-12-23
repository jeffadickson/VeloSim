module t;
  logic clk = 0;
  always #2 clk = ~clk;

  logic [3:0] d = 0;
  logic en = 0;
  int chg_cnt = 0;
  logic [3:0] last_d = 0;
  always @(d iff en) begin
    chg_cnt = chg_cnt + 1;
    last_d = d;
  end

  logic ce = 0;
  logic rst = 0;
  logic ok_sig = 0;
  int ce_cnt = 0;
  int sva_seen = 0;
  always @(posedge clk iff ce) ce_cnt = ce_cnt + 1;
  assert property (disable iff (rst) @(posedge clk iff ce) ok_sig) sva_seen = sva_seen + 1;

  int u_side = 0;
  function automatic int chk_eq(input int val, input int target);
    u_side = u_side + 1;
    return val == target;
  endfunction

  int cls_ping_val = 0;
  task automatic module_ping(input int a);
    #1;
    cls_ping_val = cls_ping_val + a;
  endtask

  class Worker;
    bit gate = 0;
    int done_cnt = 0;
    task run();
      @(posedge clk iff gate);
      module_ping(42);
      done_cnt = done_cnt + 1;
    endtask
  endclass

  logic [15:0] x16;
  logic [7:0] y8;
  logic [63:0] z64;
  logic [87:0] s88;
  logic [5:0] pa;
  logic [3:0] pb;
  logic [9:0] pr;
  int sel;
  int tv;
  int u_pick;

  initial begin
    Worker w = new();

    // 1. Multi-item wide & partial-group streaming {<< slice { ... }} RHS + LHS
    x16 = 16'habcd;
    y8 = 8'hef;
    z64 = 64'h0102_0304_0506_0708;
    s88 = {<< 8 { x16, y8, z64 }};
    if (s88 !== 88'h0807_0605_0403_0201_efcd_ab) $stop;
    x16 = 0; y8 = 0; z64 = 0;
    {<< 8 { x16, y8, z64 }} = s88;
    if (x16 !== 16'habcd || y8 !== 8'hef || z64 !== 64'h0102_0304_0506_0708) $stop;

    pa = 6'b10_1100;
    pb = 4'b0111;
    pr = {<< 4 { pa, pb }};
    if (pr !== 10'b0111_1100_10) $stop;
    pa = 0; pb = 0;
    {<< 4 { pa, pb }} = pr;
    if (pa !== 6'b00_1011 || pb !== 4'b1101) $stop;
    {<< 3 { pb }} = 5'b00001;
    if (pb !== 4'b0010) $stop;
    {>> { pb }} = 5'b01101;
    if (pb !== 4'b0110) $stop;

    // 2. Deep ternary chain (>= 20 arms)
    sel = 18;
    tv = (sel == 0) ? 100 : (sel == 1) ? 101 : (sel == 2) ? 102 : (sel == 3) ? 103 :
         (sel == 4) ? 104 : (sel == 5) ? 105 : (sel == 6) ? 106 : (sel == 7) ? 107 :
         (sel == 8) ? 108 : (sel == 9) ? 109 : (sel == 10) ? 110 : (sel == 11) ? 111 :
         (sel == 12) ? 112 : (sel == 13) ? 113 : (sel == 14) ? 114 : (sel == 15) ? 115 :
         (sel == 16) ? 116 : (sel == 17) ? 117 : (sel == 18) ? 118 : (sel == 19) ? 119 : 999;
    if (tv != 118) $stop;

    // 3. unique / unique0 / priority if passing paths & eval count
    u_side = 0; u_pick = 0;
    unique if (chk_eq(2, 1)) u_pick = 1;
    else if (chk_eq(2, 2)) u_pick = 2;
    if (u_pick != 2 || u_side != 2) $stop;

    u_side = 0; u_pick = 9;
    unique0 if (chk_eq(5, 1)) u_pick = 1;
    else if (chk_eq(5, 2)) u_pick = 2;
    if (u_pick != 9 || u_side != 2) $stop;

    u_side = 0;
    priority if (chk_eq(1, 1)) u_pick = 10;
    else if (chk_eq(2, 2)) u_pick = 20;
    if (u_pick != 10 || u_side != 1) $stop;

    // 4. Procedural @(d iff en), @(posedge clk iff ce), SVA iff, and class coro dynamic trigger + module call
    #1;
    d = 4'h3;
    #0;
    if (chg_cnt != 0) $stop;
    en = 1;
    #0;
    if (chg_cnt != 0) $stop;

    // t=2 posedge clk occurs while ce=0, ok_sig=0 (suppressed)
    #2;
    // t=3
    if (ce_cnt != 0 || sva_seen != 0) $stop;
    d = 4'h5;
    #0;
    if (chg_cnt != 1 || last_d != 4'h5) $stop;

    fork
      w.run();
    join_none
    #2;
    // t=5: enable ce for t=6 posedge, keep w.gate=0
    ce = 1;
    ok_sig = 1;
    #2;
    // t=7: ce_cnt==1, w still suspended because w.gate was 0 at t=6
    if (ce_cnt != 1 || sva_seen < 1 || w.done_cnt != 0) $stop;
    w.gate = 1;
    ce = 0;
    #5;
    // t=12: t=10 posedge woke w.run(), which awaited #1 module_ping(42) and set done_cnt=1 at t=11
    if (ce_cnt != 1 || cls_ping_val != 42 || w.done_cnt != 1) $stop;

    $write("WAVE227_2STATE_OK\n");
    $finish;
  end
endmodule
