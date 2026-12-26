module t; logic signed [6:0] r = 7'sh78; logic c = 1; logic [11:0] a,b,d,e,f,g; logic clk = 0; logic [7:0] w; logic [11:0] z;
 assign a = {(c ? r : 8'sd86), 1'b0};
 assign w = (c ? r : 8'sd86);
 assign b = {(r + 8'sd0), 1'b0}; assign d = {(c ? r : 8'sd86)}; assign e = {(r | 8'sd1), 1'b0}; 
 assign f = {((^24'hed4158) ? r : 8'sd86), 1'b0};
 assign g = {((24'hed4158 != 0) ? r : 8'sd86), 1'b0}; assign z = 12'(unsigned'((1'b1) ? r : 8'sd86));
 initial begin #1 $display("%h %h %h %h %h %h %h %h", a,w, b, d, e, f, g, z); end
endmodule
