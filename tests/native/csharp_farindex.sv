// Indices far outside a variable, which must not wrap back into it: a read gives no bit of the variable, and a write is dropped.
module csharp_farindex;
  logic [3:0][31:0] p;
  logic [0:3][31:0] up;
  logic [5:2][39:0] high;
  logic [3:0][3:0][7:0] deep;
  logic [7:0] m [0:2], below [-1:1], grid [0:2][0:2];
  logic [99:0] v;
  logic [31:0] i;
  logic [30:0] n;
  int s;
  logic [63:0] l;
  logic signed [79:0] w;
  logic [79:0] u;
  logic clk = 0;
  logic [3:0][31:0] regs = {32'd4, 32'd3, 32'd2, 32'd1};
  always_ff @(posedge clk) begin
    regs[i] <= 32'hdead;
    regs[s] <= 32'hdead;
    regs[w] <= 32'hdead;
  end
  initial begin
    p = {32'd4, 32'd3, 32'd2, 32'd1}; up = p; high = {40'd4, 40'd3, 40'd2, 40'd1}; deep = p;
    m = '{8'd7, 8'd8, 8'd9}; below = '{8'd1, 8'd2, 8'd3}; grid = '{default: 8'd6}; v = '1;
    // Each number is a multiple of a power of two plus an index inside.
    i = 32'h0800_0000; n = 31'h0800_0001; s = 32'sh1000_0002; l = 64'h0800_0000_0000_0001; w = 80'sh1_0000_0000_0000_0001; u = 80'h1_0000_0000_0000_0000;
    #1 $display("%h %h %h %h %h %h", p[i], p[n], p[s], p[l], p[w], p[u]);
    $display("%h %h %h %h %h", up[i + 3], high[i + 2], high[w], deep[n][0], deep[1][w]);
    $display("%h %h %h %h", m[w], m[u], grid[w][1], grid[1][u]);
    $display("%b %b %h %h", v[w], v[u], v[u +: 8], v[w -: 8]);
    // Literals with a sign, and with more bits than an index.
    $display("%h %h %h %h", m[1'sh1], below[1'sh1], below[4'shf], p[1'sb1]);
    $display("%h %h %b %h", p[33'h1_0000_0001], m[40'h80_0000_0001], v[65'h1_0000_0000_0000_0000], p[4'd15 + 4'd2]);
    clk = 1;
    #1 $display("%h", regs);
    p[i] = 9; p[n] = 9; p[s] = 9; p[l] = 9; p[w] = 9; m[u] = 9; grid[1][u] = 9; v[u +: 8] = 0; v[w] = 0; deep[1][w] = 9;
    $display("%h %h %h %h %h %h", p, m[0], grid[1][0], v, deep, below[-1]);
    // Those inside still work.
    i = 3; w = 2; s = 1;
    #1 $display("%h %h %h %h %h %h", p[i], p[w], up[s], high[i], m[w], grid[w][s]);
    p[w] = 5; m[w] = 5;
    $display("%h %h", p, m[2]);
    $finish;
  end
endmodule
