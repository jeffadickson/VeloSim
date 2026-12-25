// Compound assignments in constant functions size and sign their operands as at run time.
module a;
 function automatic logic [79:0] a(logic signed [2:0] x); logic [79:0] r=80'h10; r[71:0]^=x; r[3:0]+=x; return r; endfunction
 function automatic logic [79:0] b(logic signed [2:0] x); logic signed [15:0] r=-100; logic signed [15:0] q=-100; logic [15:0] u=1000; r/=x; q%=x; u/=x; return {r,q,u}; endfunction
 function automatic logic [79:0] c(logic signed [2:0] x); logic signed [15:0] r=-100, q=50; logic [7:0] u=200; r>>>=1; q<<=(3'd4+3'd4); u/=16'd300; r*=x; return {r,q,u}; endfunction
 function automatic logic [79:0] d(logic signed [2:0] x); logic signed [15:0] r=-100; logic [7:0] u=200; r-=4'd3+4'd15; r/=4'd3; u%=16'd300; u|=x; return {r,u}; endfunction
 function automatic logic [79:0] e(logic signed [2:0] x); logic signed [3:0] r[2]='{-3,2}; logic [15:0] o; r[0]+=x; r[1]*=x; o=r[0]; o-=r[1]; return {r[0],r[1],o}; endfunction
`define C(i,f) localparam logic [79:0] K``i = f(-3'sd3); initial #i $display(`"f %h %h`", K``i, f(x));
 logic signed [2:0] x=-3;
`C(1,a) `C(2,b) `C(3,c) `C(4,d) `C(5,e)
endmodule
module b; logic [3:1][0:0] v=7; logic [2:0] w=7;
 function automatic int a(logic [3:1][0:0] a0); case (((&2'h1) ? (!4'h1) : (~&a0))) 1'd0, 1'd1: return 1; default: return 2; endcase endfunction
 function automatic int b(logic [3:1][0:0] a0); return (~&a0); endfunction
 function automatic int c(logic [2:0] a0); case ((a0[0] ? (~&a0): 1'b0)) 1'd0: return 1; default: return 2; endcase endfunction
 function automatic int d(logic [2:0] a0); case (~&a0) 1'd0: return 1; default: return 2; endcase endfunction
 function automatic logic [79:0] e(logic [3:1][0:0] a0); logic [79:0] r=80'h10; r[71:0]^=($signed(a0)>>>5'(6'h0)); return r; endfunction
 function automatic logic [79:0] f(logic [3:1][0:0] a0); logic [79:0] r=80'h7fabcd; int i=2;  r[i +: 14] = {a0, i, (i << 5'(r[(i) + 8 -: 9]))}; return r; endfunction
 function automatic logic [79:0] g(logic [3:1][0:0] a0); logic [128:0] r=3; int i=0; do begin r=(8'hff&9'd0); r^=3; i++; end while(i<3); return r; endfunction
 localparam int A=a(7),B=b(7),C=c(7),D=d(7); localparam logic [79:0] E=e(7),F=f(7),G=g(7);
 initial begin #9 $display("%0d %0d %0d %0d %h %h %h",A,B,C,D,E,F,G); $display("%0d %0d %0d %0d %h %h %h",a(v),b(v),c(w),d(w),e(v),f(v),g(v)); end endmodule

module t;
    a a();
    b b();
    initial #100 $finish;
endmodule
