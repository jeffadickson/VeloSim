module t;
class B;
 int v;
endclass
class C extends B;
 function new(bit [3:0] x=13); v=x;endfunction
endclass
B b;
initial begin
 for(int i=0;i<256;i++) begin
   b=C::new(i);
   if(b.v != i%16) $stop;
   b=C::new;
   if(b.v != 13) $stop;
 end
 $display("sweep done"); $finish;
end
endmodule
