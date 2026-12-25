// $past, $stable, $changed, $rose and $clog2 of values wider than 64 bits.
module t; logic clk=0; logic [149:0] a=0; logic [149:0] p,p3; logic s,c,r; logic f=0; int cl;
 always #5 clk=~clk;
 always @(posedge clk) begin p<=$past(a); p3<=$past(a,3); s<=$stable(a); c<=$changed(a); r<=$rose(a); cl<=$clog2(a); end
 as: assert property (@(posedge clk) f |-> a==$past(a)) else $display("%0t moved",$time);
 a2: assert property (@(posedge clk) f |-> $stable(a)) else $display("%0t unstable",$time);
 a3: assert property (@(posedge clk) f |-> $past(a,2)[149:140]!=10'h3ff) else $display("%0t top",$time);
 initial begin for (int i=0;i<9;i++) begin @(negedge clk); $display("%h %h %b%b%b %0d",p,p3,s,c,r,cl);
  if (i==1) a=150'h1; if (i==2) a={1'b1,149'h0}; if (i==3) f=1; if (i==4) a='1; if(i==5) a=a-1; if (i==7) a=150'h1_0000_0000_0000_0001; end $display("WIDEPAST_OK"); $finish; end
endmodule
