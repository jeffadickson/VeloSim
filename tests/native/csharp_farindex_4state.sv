// In a four-state model an index far outside a variable reads X, and a write there is dropped.
module csharp_farindex_4state;
  logic [3:0][31:0] p;
  logic [3:0][3:0][7:0] deep;
  logic [31:0] i;
  int s;
  logic signed [79:0] w;
  initial begin
    p = {32'd4, 32'd3, 32'd2, 32'd1}; deep = p;
    i = 32'h0800_0000; s = 32'sh1000_0002; w = 80'sh1_0000_0000_0000_0001;
    $display("%h %h %h %h %h", p[i], p[s], p[w], deep[i][0], p[1'sb1]);
    p[i] = 9; p[s] = 9; p[w] = 9;
    i = 3; w = 2;
    $display("%h %h %h", p, p[i], p[w]);
    $finish;
  end
endmodule
