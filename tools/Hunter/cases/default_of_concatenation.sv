module t; logic [3:0] a = 3, b = 9; logic [7:0] w [2]; logic [7:0] r [2]; logic clk = 0; logic [3:0] q[4]; typedef struct packed {logic [3:0] x, y;} s_t; s_t z [2];
 always_comb w = '{default:{a,b}};
 always @(posedge clk) r <= '{default:{a,b}};
 always_comb q = '{default:{4{a[0]}}};
 always_comb z = '{default:{b,a}};
 initial begin #1 clk = 1; #1 $display("%h %h  %h %h  %h %h  %h %h", w[0], w[1], r[0], r[1],q[0],q[3],z[0],z[1]); end
endmodule
