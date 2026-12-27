// A force or release of some bits takes them from an earlier force of the whole signal that follows an expression.
module t; logic [15:0] v = 0, w = 16'h1234, x; logic [15:0] u; int i = 4; logic signed [7:0] c = 0; wire [15:0] n; assign n = w ^ 16'hffff; assign x = v + 1; assign u = w;
 initial begin force v = w; force c = w[7:0] + 1; force n = w; force u = w + 1; #1 $display("%h %h %h %h %h", v, c, n, x, u);
 force v[3:0] = 9; force c[7:4] = w[3:0]; force n[7:4] = 4'hf; force u[15:8] = 0; #1 $display("%h %h %h %h %h", v, c, n, x, u); w = 16'h5678; #1 $display("%h %h %h %h %h", v, c, n, x, u);
 release v[3:0]; release c[7:4]; release n[7:4]; release u[15:8]; #1 $display("%h %h %h %h %h", v, c, n, x, u); v = 16'haaaa; c = 1; w = 16'h9abc; #1 $display("%h %h %h %h %h", v, c, n, x, u);
 force v = w + 1; w = 16'h1111; #1 $display("%h %h %h %h %h", v, c, n, x, u); force v[15:0] = 3; w = 2; #1 $display("%h %h %h %h %h", v, c, n, x, u); release v; release c; release n; release u; v = 5; w = 7; #1 $display("%h %h %h %h %h", v, c, n, x, u); $finish; end endmodule
