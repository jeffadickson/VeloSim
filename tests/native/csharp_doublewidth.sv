// A vector passed to a port of twice its width fills only the lower half, also if the port is an array of two such parts.
module child(input logic [75:0] i, output logic [1:0][75:0] o, output logic [151:0] p, output logic signed [1:0][75:0] n);
  assign o = i; assign p = i; assign n = $signed(i);
endmodule
module t;
  logic [75:0] i = 76'h85a123456789abcdef1; logic [1:0][75:0] o, n, both; logic [151:0] p;
  child c(.*);
  assign both = {2{i}};
  initial begin
    #1 $display("%h\n%h\n%h\n%h", o, p, n, both);
    i = 76'h1; #1 $display("%h %h\n%h %h\n%h", o[1], o[0], n[1], n[0], both);
    $finish;
  end
endmodule
