// Parts of constants with don't care digits, chosen while the simulation runs. The reference
// has the digits and the mask in separate constants.
package p; typedef struct packed {logic [7:0] m; logic [7:0] n;} s_t;
 localparam logic [3:0][7:0] T={8'h1?,8'b0?10_1?0?,8'h?5,8'h3c};
 localparam logic [3:0][7:0] V={8'h10,8'b0010_1000,8'h05,8'h3c}, K={8'hf0,8'b1011_1010,8'h0f,8'hff};
 localparam logic [3:0][7:0] Z={8'h1x,8'b0z10_1x0z,8'hz5,8'h3c};
 localparam s_t [1:0] ST={{8'h4?,8'h?7},{8'b1??0_0011,8'h2?}};
 localparam logic [1:0][79:0] W={80'h1?,80'h?5};
endpackage
module t; import p::*; logic [7:0] a; logic [1:0] s; logic c; logic [16:0] o, r; int bad=0;
 function automatic logic hit(logic [7:0] x,v,k); return (x&k)==(v&k); endfunction
 logic y; assign y=hit(a,V[s],K[s]);
 always_comb begin r='0;
  r[0]=y; r[1]=!y; r[2]=y|(a==8'h77); r[3]=c?a[3:0]==9:a[7:4]==6; r[4]=hit(a,s[0]?8'h40:8'h83,s[0]?8'hf0:8'h9f);
  r[5]=c?a[3:0]==7:a[7:4]==2; r[6]=y; r[7]=(a[3:0]&K[s][3:0])==(V[s][3:0]&K[s][3:0]);
  r[8]=y; r[9]=y; r[10]=!y&&hit(a,c?8'h40:8'h83,c?8'hf0:8'h9f); r[11]=y; r[12]=c?a[7:4]==1:a[3:0]==5&&a[7:4]==0; r[13]=s==0&&a==8'h3c||s==1&&a[3:0]==5; r[14]=c?hit(a,8'h30,8'hf0):y;
  r[15]=!(s==0&&a==8'h3c); r[16]=y; end
 always_comb begin o='0;
  o[0]=a==?T[s]; o[1]=a!=?T[s]; o[2]=a inside {T[s],8'h77}; o[3]=a==?(c?8'h?9:8'h6?); o[4]=a==?ST[s[0]].m; o[5]=a==?ST[c].n; o[6]=a==?T[s][7:0]; o[7]=a[3:0]==?T[s][3:0];
  casez(a) T[s]: o[8]=1; default:; endcase
  casex(a) T[s]: o[9]=1; ST[c].m: o[10]=1; default:; endcase
  case(a) inside T[s]: o[11]=1; default:; endcase
  o[12]={72'h0,a}==?W[c] && (c||a[7:4]==0); 
  casez(a) Z[s]: o[13]=1; default:; endcase
  o[14]=a==?(c?8'h3?:T[s]); o[15]=a!==Z[s]; o[16]={a,a[3:0]}==?{T[s],a[3:0]}; end
 initial begin 
  for(int j=0;j<8;j++) for(int i=0;i<256;i++) begin a=8'(i); {c,s}=3'(j); #1 if (o!==r) begin bad++; end end if (bad == 0) $display("WILDPARTS_OK"); else $display("WILDPARTS_BAD %0d", bad); $finish; end
endmodule
