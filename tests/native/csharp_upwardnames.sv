package p; typedef struct packed{logic [8:0] next; logic we; logic h;} dv_t; typedef struct packed{logic s;} l_t;
typedef struct packed{l_t lock; dv_t dv;} k_t; typedef struct packed{dv_t data;} e_t;
typedef struct packed{logic rst; k_t [3:0]K; e_t [3:0][2-1:0]E;} in_t; typedef struct packed{logic [4:0] entry; logic en;} rd_t; endpackage
module kv(input p::rd_t [1:0] rd, output logic [8:0] o); p::in_t hi; always_comb begin hi='0; hi.K[1].dv.next=9'h55; hi.E[2][1].data.next=9'h77; end assign o=hi.K[2].dv.next; endmodule
module top_up; p::rd_t [1:0] rd; logic [8:0] o; assign rd[0]='{5'd3,1'b1}; assign rd[1]='{5'd9,1'b0}; kv k(.*); endmodule
// A path of a module that nothing here declares starts at an enclosing instance or its module (IEEE 1800-2023 23.8).
module mon_up;
  int s = 1;
  logic [8:0] w;
  assign w = t.d.k.hi.E[s+1][1].data.next;
  initial begin
    #1 $display("%h %h %h", t.d.k.hi.K[s].dv.next, t.d.k.hi.K[1].dv.next, w);
    $display("%h %h %b", t.d.k.rd[s].entry, t.d.k.rd[0].entry, t.d.k.rd[s-1].en);
  end
endmodule
// The logarithm of a value wider than 64 bits, and elements of an interface array in another module.
`define B {32'h1004_0000, 32'h1001_1000, 32'h1000_8000, 32'h1000_0000}
`define M {32'h1004_FFFF, 32'h1001_1FFF, 32'h1000_8FFF, 32'h1000_7FFF}
`define K (`B ^ `M)
`define W(n) $clog2((`K >> (32*n)) & {32{1'b1}})
interface bus_up #(parameter AW=32)(input logic c); logic [AW-1:0] haddr; logic [63:0] hrdata; endinterface
module port_up #(parameter AW=8)(input logic [AW-1:0] a, output int w); assign w=$bits(a)+a; endmodule
module dut; bus_up #(.AW(32)) r[0:3](1'b0); int w,v;
 port_up #(.AW(`W(0))) s0(.a(r[1].haddr[`W(0)-1:0]),.w(w));
 port_up #(.AW(`W(2))) s2(.a(r[2].haddr[`W(2)-1:0]),.w(v));
 initial begin r[1].haddr=32'hffff_0003; r[2].haddr=32'h1005; r[2].hrdata=64'h12345678_9abcdef0; end
endmodule
module mon_if; genvar i; for (i=0;i<4;i=i+1) begin initial if (i==2) begin #4 $display("%h %h %h", t.x.r[i].haddr, t.x.r[i].hrdata[63:32], t.x.r[i].hrdata[31:0]); end end endmodule
// Signals wider than 65,536 bits.
module t;
  top_up d();
  mon_up mu();
  dut x();
  mon_if mi();
  logic [0:3100][31:0] big;
  typedef struct packed { logic [0:1999][31:0] a; logic [0:1157][31:0] b; } bt;
  bt q;
  initial begin
    #2 $display("%0d %0d %0d %0d", `W(0), `W(2), x.w, x.v);
    big = '0; big[3000] = 7;
    q = '0; q.a[1999] = 5; q.b[1] = big[3000];
    $display("%0d %0d %0d", big[3000], q.a[1999], q.b[1]);
    #5 $display("UPWARDNAMES_OK");
    $finish;
  end
endmodule
