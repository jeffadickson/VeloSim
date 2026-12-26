module t; logic [15:0] a,b,c,d,e,f; int q = 7, z = 5; logic signed [7:0] s = -2;
 initial begin a = 2'(($countones(q) ^ 9'(z))); #1; b = 2'($countones(q)); c = 2'(q ^ 9'(z)); d = 2'(s); e = 4'(9'(z) + s); f = $countones(q) ^ 9'(s);
 $display("%h %h %h %h %h %h", a,b,c,d,e,f); $finish; end
endmodule
