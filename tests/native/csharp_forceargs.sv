// A force whose value comes from arguments and variables of the running task. The force outlives them.
module forceargs_part; logic v = 0; logic [6:0] a = 1; logic [99:0] w = 2; logic [3:0] arr[2] = '{1,2}; wire [6:0] n = a + 1; logic [6:0] y; always_comb y = a ^ 7'(w); endmodule
module forceargs; forceargs_part d(); logic [6:0] g = 9;
 task automatic wr(input [6:0] addr, input [99:0] data, input int i, input logic [3:0] el[2]); 
  force d.a = addr; force d.w = data; force d.a[1:0] = 2'(i); force d.n = addr + 7'd1; force d.v = addr[0] ^ el[1][0]; #1 $display("%h %h %h %h %h", d.a, d.w, d.n, d.v, d.y);
  d.a = 3; #1 $display("%h", d.a); endtask
 task automatic cc(input [7:0] x); force {d.v, d.a} = x; #1 $display("cc %h %h", d.v, d.a); release {d.v, d.a}; endtask
 task automatic lo(input int n); for (int k = 0; k < n; k++) begin automatic int m = k * 3; force d.a = m[6:0] + n; #1 $display("%h", d.a); if (k == 1) release d.a; end endtask
 initial begin wr(7'h55, 100'habcdef0123456789abcdef, 2, '{4'd3, 4'd4}); release d.a; release d.w; release d.n; release d.v; d.a = 7; #1 $display("%h %h %h", d.a, d.w, d.n); cc(8'h9c);
  lo(4); #1 $display("%h", d.a);
  $finish; end endmodule
