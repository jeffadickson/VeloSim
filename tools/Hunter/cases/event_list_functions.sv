module t; logic [3:0] a = 0; logic [7:0] mem[16]; logic [7:0] q, q2, q3, q4, q5, q6, q7; struct packed {logic [3:0] f; logic [3:0] g;} s = 0; logic [3:0] tmp; integer i; logic en = 0, clk = 0; localparam logic [7:0] R[2] = '{5, 6};
 function logic [7:0] fm(input [3:0] x); fm = mem[x]; endfunction
 function logic [7:0] fa(input [3:0] x); fa = x + 1; endfunction
 always @(a) q = mem[a];
 always @(a or mem[a]) q2 = mem[a];
 always @(s.f) q3 = {s.f, s.g};
 always @(s) q4 = {s.f, s.g};
 always @(a) q5 = fm(a);
 always @(a) q6 = fa(a);
 always @(a or en) begin tmp = a; if (en) q7 = tmp + R[a[0]]; else for (i = 0; i < 4; i = i + 1) q7[i] = tmp[3 - i]; end
 always @(clk or a) begin if (clk) tmp2 = a; end logic [3:0] tmp2;
 task show; #1 $display("%0t %h %h %h %h %h %h %h %h", $time, q, q2, q3, q4, q5, q6, q7, tmp2); endtask
 initial begin for (int k = 0; k < 16; k++) mem[k] = k * 3; show; a = 1; show; mem[1] = 99; show; a = 2; show; s.g = 5; show; s.f = 3; show; s.g = 1; show; en = 1; show; a = 7; show; clk = 1; show; a = 3; show; clk = 0; show; a = 4; show; mem[4] = 1; show; $finish; end
endmodule
