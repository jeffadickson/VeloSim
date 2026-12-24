module t;
int d[int];int a,b,x,y,i;
initial begin
 d[-4]=1;d[0]=2;d[7]=3;
 for(i=-10;i<=10;i++) begin
   x=i;y=i;a=d.next(x);b=d.prev(y);
   if(a!=(i<7) || b!=(i>-4)) $stop;
   if(x!=(i< -4 ? -4 : i<0 ? 0 : i<7 ? 7 : i)) $stop;
   if(y!=(i>7 ? 7 : i>0 ? 0 : i> -4 ? -4 : i)) $stop;
 end
 $display("sweep %0d",d.num());$finish;
end
endmodule
