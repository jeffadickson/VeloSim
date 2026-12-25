// Forces of parts of a signal that follow the variables in their expressions (IEEE 1800-2023 10.6.2).
package p; typedef struct packed{logic [8:0] next; logic we; logic h;} dv_t;
typedef struct packed{dv_t dv;} k_t; typedef struct packed{logic r; k_t [3:0][9:0]K;} in_t; endpackage
module kv(output logic [8:0] o,output logic w); p::in_t hi; logic [8:0] base=1; logic [31:0] n=5; logic [31:0] arr[2]; always_comb begin hi='0; hi.K[1][3].dv.next=base; end assign o=hi.K[1][3].dv.next; assign w=hi.K[1][3].dv.we; endmodule
module top_f; logic [8:0] o; logic w; kv k(.*); endmodule
`define P t.x
module drv_f; logic clk=0; logic [31:0] seed[2]; int s=0;
 for (genvar i=1;i<2;i++) begin
  always @(posedge clk) begin
   if (s==0) begin force `P.k.hi.K[i][i+2].dv.we=1'b1; force `P.k.hi.K[i][3].dv.next=seed[1][8:0]; end
   else if (s==1) begin force `P.k.hi.K[i][3].dv.next[2]=1'b1; end
   else if (s==2) begin release `P.k.hi.K[i][3].dv.we; force `P.k.hi.K[i][3].dv.next='1; end
   else if (s==3) begin release `P.k.hi.K[i][3].dv.next; end
   s<=s+1;
  end end
 task go(input logic [31:0] a); force `P.k.n=a; #1 $display("n %0d",`P.k.n); a=a+1; #1 $display("n %0d",`P.k.n); release `P.k.n; endtask
 initial begin seed[1]=32'h33; seed[0]=0; #1 $display("%h %b",`P.o,`P.w);
  for (int j=0;j<5;j++) begin clk=1; #1 clk=0; $display("%0d: %h %b",j,`P.o,`P.w); seed[1]=seed[1]+1; #1 $display("   %h %b",`P.o,`P.w); `P.k.base=j+2; #1; $display("   %h %b",`P.o,`P.w); end
  go(9); end
endmodule

// The same on signals and parts wider than 64 bits.
module kv_w(input logic [199:0] base); logic [199:0] w; logic [31:0] s; always_comb w=base; always_comb s=base[31:0]; endmodule
module wide_parts; logic [199:0] base=200'h1111, src=200'hff00; logic [7:0] n=3; int z; kv_w k(base); 
 task show; #1 $display("%h %h", k.w, k.s); endtask
 initial begin #100 show(); force k.w=src+1; force k.s[15:4]={n,4'h9}; show(); src=200'hff00_0000_0000_0000_0000_0000_0000; n=8'h44; show();
  force k.w[100:20]={src[80:1],1'b1}; show(); src='1; show(); force k.w[27:24]=4'h0; force k.s[7:0]=8'h5a; show(); src='0; n='0; show(); base='1; show();
  release k.w[99:0]; release k.s[11:8]; show(); src='1; n='1; base='0; show(); release k.w; release k.s; show();
  z=$urandom_range(5,5); force k.s=z; force k.w={168'h0,$urandom_range(32'h7,32'h7)}; show(); z=6; show(); end
endmodule
// A block that takes some bits back from a force in a block after it.
module two_blocks; logic [99:0] w; logic [31:0] n; logic [7:0] a=1; logic z=0; logic e1=0,e2=0;
 always_comb w={100{z}}; always_comb n={32{z}};
 always @(posedge e1) begin release w[40:3]; force n[5:2]=4'h9; end
 always @(posedge e2) begin force w[70:1]={62'd0,a}; force n[11:0]={4'd0,a}; end
 initial begin #201 e2=1; #1 $display("%h %h",w,n); a=2; #1 $display("%h %h",w,n); e1=1; #1 a=8'hff; #1 $display("%h %h",w,n);
 release w; release n; #1 a=3; #1 $display("%h %h",w,n); z=1; #1 $display("%h %h",w,n); end
endmodule
module t;
  top_f x();
  drv_f a();
  wide_parts b();
  two_blocks c();
  initial #1000 begin
    $display("PARTFORCES_OK");
    $finish;
  end
endmodule
