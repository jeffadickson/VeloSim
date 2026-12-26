// Parts of the elements of queues in arrays: packed dimensions and fields, IEEE 1800-2023 7.4 and 7.10.
module csharp_rowparts;
 typedef logic [3:0] v_t; int k = 0; typedef struct packed {logic [2:0] a; logic [1:0][3:0] b;} s_t;
 v_t [4:0] q[0:1][$] = '{'{20'h1}, '{}}; logic [2:1][7:0] d[3:2][]; s_t [1:0] m[1:0][int]; logic [1:0][7:0] w[0:1][0:1][$];
 s_t [1:0] r[$][$]; logic [1:0][7:0] f[0:1][$];
 initial begin
  q[k].push_back(20'h12345); q[k][q[k].size()-1][2] = 4'hf; $display("%h %h %h %h", q[0][1], q[k][1][3], q[0][$], q[k][0][1:0]);
  d[k+2] = new[2]; d[k+2][1] = 16'habcd; d[2][0][2] = 8'h77; $display("%h %h %h %p", d[2][1], d[2][1][1], d[k+2][0], d[2]);
  m[1][5] = 22'h1234; m[1][5][1].b[1] = 4'h9; $display("%h %h %0d", m[k+1][5], m[1][5][1].b, m[1].num());
  w[1][k] = '{16'h0102, 16'h0304}; w[1][k][1][0] = 8'hee; $display("%h %h %h", w[1][0][1], w[k+1][0][0][1], w[1][0][1][0][3:0]);
  r.push_back('{22'h1234}); r[0][0][1].b[1] = 9; r[k][0][0].a = 5; $display("%h %h %h", r[0][0], r[0][k][1].b[1][3:1], r[0][0][0].a);
  f[k].push_back(16'h1234); f[0][k][k][k+:4] = 4'h9; $display("%h %h %h", f[0][0], f[k][0][1][3:0], f[0][k][1][k+4+:4]);
  $finish; end
endmodule
