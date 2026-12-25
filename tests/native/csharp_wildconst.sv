// Every way that a constant with don't care digits reaches a comparison. The sum was the same
// with Verilator 5.050.
package p;
 localparam logic [7:0] A=8'h1?, B=8'b10xx_z011;
 localparam logic [1:0][7:0] PK={8'h2?,8'h?5};
 typedef struct packed {logic [7:0] m; logic [7:0] n;} s_t;
 localparam s_t S='{m:8'h4?,n:8'h?7};
 localparam logic [15:0] C2={A,8'h?8};
endpackage
module sub import p::*; #(parameter logic [7:0] P=8'h0, parameter int N=1, parameter logic [N-1:0][7:0] V='0, parameter s_t Q='0)(input logic [7:0] a, output logic [19:0] o, output logic [2:0] o2);
 localparam logic [7:0] L=P;
 localparam logic [7:0] M=V[1];
 function automatic logic f(input logic [7:0] x); return x inside {L}; endfunction
 always_comb begin o='0;
  o[0]=a inside {P}; o[1]=a==?L; o[2]=a==?M; o[3]=a==?V[0]; o[4]=a==?Q.m; o[5]=a inside {Q.n};
  casez(a) L:o[6]=1; M:o[7]=1; default:; endcase
  casex(a) V[1]:o[8]=1; Q.m:o[9]=1; default:; endcase
  o[10]=f(a); o[11]=a!=?V[1];
  case(a) inside V[0]:o[12]=1; Q.m:o[13]=1; default:; endcase
  o[14]=a==?{V[0][7:4],4'b01?1};
  o[15]=a==?(N>1?8'h?9:8'h?8);
  o[16]=a==?V[1][7:0];
 end
 for(genvar i=0;i<N;i++) begin:g localparam logic [7:0] K=V[i]; if(i<3) assign o2[i]=a==?K; end
endmodule
module t; import p::*; logic [63:0] sum=0; logic [7:0] a; logic [19:0] o; logic [2:0] o2; logic [15:0] r;
 sub #(.P(8'h1?),.N(3),.V({A,8'h2?,8'h?5}),.Q(S)) u(.*);
 always_comb begin r='0; r[0]=a==?A; r[1]=a==?B; r[2]=a==?PK[0]; r[3]=a==?PK[1];  r[6]=a==?S.m; r[7]=a==?S.n; r[8]=a==?C2[15:8]; r[9]=a==?C2[7:0]; r[10]={a,a}==?C2; r[11]=a inside {[8'h30:8'h33],PK[1]}; r[12]={a,a}==?S; r[13]=a==?{2{4'b1?0?}}; r[14]=a==?8'(4'b1??1); r[15]=a==?p::A; end
 initial begin for(int i=0;i<256;i++) begin a=8'(i); #1 sum=sum*31+{a,o,o2,r}; end $display("WILDCONST %h", sum); $finish; end
endmodule
