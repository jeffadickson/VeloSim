// Force and release in a four-state model, and variables that are stored to at once and later.
module forced_part(input [3:0] a, output [3:0] y, output reg [3:0] z);
  assign y = a + 1;
  always @(a) z = a ^ 4'hf;
endmodule
module forces(input clk);
  reg [7:0] n = 0;
  reg [7:0] v, w, comb; reg [99:0] big = 0; reg [3:0] a = 0, r = 0;
  wire [7:0] net; wire [3:0] y, z; tri [3:0] bus; wire dang;
  assign net = {4'b0, r} + n;
  assign bus = n[0] ? 4'bzz10 : 4'bz01z;
  forced_part s(.a(a), .y(y), .z(z));
  always @(posedge clk) begin
    n <= n + 1; v <= n; r <= r + 3; a <= n[3:0]; big <= {big[91:0], n};
    w = n + 1;
  end
  always @(n or r) comb = n + r;
  always @(negedge clk) begin
    case (n)
      2: begin force v = 8'h5x; force net[3:0] = r; force big[70:60] = 11'h7z1; end
      3: begin force comb = 8'haa; force s.y = 4'b1xz0; force bus[1:0] = 2'b11; end
      4: begin release v; $display("force v rel %b", v); force dang = 1; force w[7:4] = 4'hz; end
      5: begin release net[1:0]; release comb; $display("force c rel %b", comb); force {v[1:0], w[1:0]} = 4'b1x10; end
      6: begin release net; release s.y; release bus; release dang; force s.z = a; force v[3:2] = n[1:0]; end
      7: begin release big; release w; force net = {r, r}; end
      8: begin release v[1:0]; force net[5:2] = n[3:0]; end
      9: begin release net[7:4]; release s.z; release v; end
      10: begin release net; end
    endcase

  end
  always @(posedge clk) $display("force %0d v=%b w=%b comb=%b net=%b y=%b z=%b bus=%b d=%b big=%h", n, v, w, comb, net, y, z, bus, dang, big);
endmodule

module both(input clk);
  reg [7:0] n = 0, a = 0, b, c; reg [7:0] d; real r; string s = "init"; reg [3:0] lo;
  always @(posedge clk) begin
    n <= n + 1;
    a <= n; a = 8'h55;
    b[3:0] <= n[3:0]; b = 8'hxz; b[7] <= n[1];
    if (n[0]) c <= n; c[1:0] = 2'b10;
    r = 1.5; if (n[1]) r <= n; r = r + 1;
    if (n[1]) s <= "nba"; s = "now";
    if (n == 7) begin b[n[1:0] +: 2] <= 2'b11; b[3'bx] <= 0; end
    d[7:4] <= n;
  end
  always @* d[3:0] = n + 1;
  always @(negedge clk) $display("both %0d a=%b b=%b c=%b d=%b r=%0.2f s=%s", n, a, b, c, d, r, s);
endmodule

module csharp_forces_4state(input clk);
  forces a(clk); both b(clk);
  int steps = 0;
  always @(posedge clk) begin steps <= steps + 1; if (steps == 15) $finish; end
endmodule
