// Repeated, joined and constant choices with don't care digits, some chosen at run time.
module t; logic [7:0] a; logic c; logic [5:0] o; localparam logic [3:0][3:0] T={4'h?,4'b1?0?,4'bx1x1,4'h3}; logic [1:0] s; int bad=0;
 function automatic logic hit(logic [3:0] x, logic [1:0] s); case (s) 0: return x==3; 1: return x[2]&&x[0]; 2: return x[3]&&!x[1]; default: return 1; endcase endfunction
 always_comb begin o[0]=a==?{2{T[s]}}; o[1]=a==?{2{c?4'b1?0?:4'h2}}; o[2]=a==={8{1'b0 ? 1'bx:(1'b1 ? 1'b0:1'bx)}}; o[3]=a==={8{c?1'bx:1'b1}}; o[4]=a==?{4{1'b1 ? 2'b1? :2'b0}}; o[5]=a inside {{T[s],{2{c,1'b?}}}}; end
 initial begin for(int j=0;j<8;j++) for(int i=0;i<256;i++) begin a=8'(i); {c,s}=3'(j); #1
  if (o!=={hit(a[7:4],s)&&a[3]==c&&a[1]==c, (a&8'haa)==8'haa, !c&&a==8'hff, a==0, c?hit(a[7:4],2)&&hit(a[3:0],2):a==8'h22, hit(a[7:4],s)&&hit(a[3:0],s)}) begin bad++; end end if (bad == 0) $display("WILDREPEAT_OK"); else $display("WILDREPEAT_BAD %0d", bad); $finish; end endmodule
