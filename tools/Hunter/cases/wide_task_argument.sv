module t; logic clk = 0; logic [511:0] m = 0; logic [7:0] n = 0; logic ack = 0;
 always #5 clk = ~clk;
 always @(posedge clk) begin ack <= ^m; n <= n + 1; end
 task automatic put(input [31:0] i, input [511:0] x); begin @(negedge clk); m = x; n = i[7:0]; #1; $display("%h %0d %b", m, n, ack); @(negedge clk); m = 0; end endtask
 initial begin put(3, 1); put(4, {16{32'h89abcdef}}); repeat (2) @(posedge clk); put(5, '1); $display("%b", ack); $finish; end
endmodule
