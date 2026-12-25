package p;
  typedef enum bit [1:0] {IDLE, LOAD, STORE, SWAP} op_e;
  class field_t; rand bit [31:0] value; int w=8; constraint c_v { value < (1 << w); } endclass
  class reg_t; rand field_t field; rand field_t ctl; string n; function new(); field=new; ctl=new; endfunction
    constraint c_r { field.value != ctl.value; } endclass
  class item; rand op_e op; rand bit [15:0] data; rand bit [3:0] tag; int hooks;
    constraint c_tag { tag < 15; }
    constraint c_op { op dist {LOAD := 4, STORE := 4, SWAP := 1}; op != IDLE; }
    constraint c_data { op == SWAP -> data > 16'h8000; solve op before data; }
    function void post_randomize(); hooks++; endfunction
  endclass
  class item2 extends item; rand int unsigned len; rand byte unsigned pay[]; randc bit [2:0] id;
    constraint c_len { pay.size() == len; len inside {[2:6]}; }
    constraint c_pay { foreach (pay[i]) { pay[i] inside {[10:20], 99}; if (i > 0) pay[i] != pay[i-1]; } }
    constraint c_sum { if (op == LOAD) { data[3:0] == tag; } else { data % 7 == 3; } }
  endclass
  class user; op_e op=STORE; bit [15:0] data=5; int errs;
    task run(); item it=new; bit [15:0] lim=100;
      for (int i=0;i<50;i++) begin
        if (!it.randomize() with { op == local::op; data == local::data; } || it.op!=STORE || it.data!=5) errs++;
        if (!it.randomize() with { data < lim; tag == i % 10; } || it.data>=100 || it.tag != i%10) errs++;
      end
    endtask
  endclass
endpackage
module t; import p::*;
  initial begin reg_t r; item a; item2 b; user u; int h[4]; int ids; int bad;
    r=new; a=new; b=new; u=new;
    for (int i=0;i<60;i++) begin
      if (!r.randomize() with { field.value == 9; }) begin $display("BAD1"); $finish; end
      if (r.field.value!=9 || r.ctl.value==9 || r.ctl.value>255) begin $display("BAD2 %0d %0d",r.field.value,r.ctl.value); $finish; end
      if (r.randomize() with { field.value == 9; ctl.value == 9; }) begin $display("BAD3"); $finish; end
    end
    for (int i=0;i<900;i++) begin if (!a.randomize()) begin $display("BAD4"); $finish; end h[a.op]++; if (a.op==SWAP && a.data<=16'h8000 || a.tag==15) bad++; end
    if (h[0]!=0 || bad!=0 || a.hooks!=900 || h[3]<50 || h[3]>160 || h[1]<300) begin $display("BAD5 %p %0d",h,bad); $finish; end
    for (int i=0;i<64;i++) begin
      if (!b.randomize()) begin $display("BAD6"); $finish; end
      if (b.pay.size()!=b.len || b.len<2 || b.len>6) begin $display("BAD7 %0d %0d",b.pay.size(),b.len); $finish; end
      foreach (b.pay[k]) if (!(b.pay[k] inside {[10:20],99}) || (k>0 && b.pay[k]==b.pay[k-1])) begin $display("BAD8"); $finish; end
      if (b.op==LOAD ? b.data[3:0]!=b.tag : b.data%7!=3) begin $display("BAD9"); $finish; end
      ids |= 1<<b.id; if (i%8==7) begin if (ids!=255) begin $display("BAD10 %0h",ids); $finish; end ids=0; end
    end
    if (!b.randomize() with { pay.size() == 3; pay[1] == 99; }) begin $display("BAD11"); $finish; end
    if (b.len!=3 || b.pay[1]!=99) begin $display("BAD12"); $finish; end
    b.c_len.constraint_mode(0); if (b.c_len.constraint_mode()) $display("BAD13");
    if (!b.randomize() with { len == 50; pay.size() == 1; } || b.len!=50) begin $display("BAD14"); $finish; end
    b.data.rand_mode(0); b.data=16'h13; b.c_sum.constraint_mode(0);
    if (!b.randomize() || b.data!=16'h13) begin $display("BAD15"); $finish; end
    u.run(); if (u.errs) begin $display("BAD16 %0d",u.errs); $finish; end
    $display("SOLVEROBJECTS_OK"); $finish; end
endmodule
