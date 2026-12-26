module t; logic [15:0] d = 0; logic [1:0] s = 0; logic [3:0] y, z; logic [0:7] r = 0; logic [7:0] u, v; int n = 0, k = 0;
 always @(d[7:0] or d[15:8] or s[1:0]) begin case (s[1:0]) 0: y = d[3:0]; 1: y = d[7:4]; 2: y = d[11:8]; default: y = d[15:12]; endcase end
 always @(d[3] or d[2:0] or s) z = d[3:0] + s;
 always @(r[0:3] or r[4:7]) u = r;
 always @(r[0:3] or r[5:7]) v = r;
 initial begin repeat (12) begin #1 d = d * 5 + 16'h1235; s = s + 1; r = r * 3 + 8'h11; #1 $display("%h %h %h %h", y, z, u, v); r[4] = ~r[4]; #1 $display("%h %h", u, v); end $finish; end
endmodule
