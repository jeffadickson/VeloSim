// Nets with several drivers: drivers of some bits, inout ports, pulls, strengths, and wired nets.
module parts(input clk);
  reg [3:0] n = 0; tri [7:0] bus; wire [3:0] low; 
  assign bus[3:0] = n[0] ? n : 4'bz; assign bus[3:0] = n[0] ? 4'bz : ~n; assign bus[7:4] = 4'bz;
  assign {bus[7:6]} = n[1] ? 2'b10 : 2'bzz;
  pullup (low[0]); assign low[0] = n[2] ? 1'b0 : 1'bz; assign low[3:1] = 0;
  reg clk2 = 0; reg [3:0] d = 0, q = 0, q3; reg [2:0] ph = 0; wire ck3 = clk & n[0]; 
  always @(posedge clk) begin clk2 = ~clk2; d <= n; end
  always @(posedge clk2) q <= d;
  always @(posedge ck3) q3 <= d;
  always @(posedge clk) begin n <= n + 1; $display("parts %d %b %b %d %d %d", n, bus, low, d, q, q3); end
endmodule

module drv(input en, input [3:0] v, output [3:0] o); assign o = en ? v : 4'bz; endmodule
module io(inout [3:0] p, input en, input [3:0] v, output [3:0] seen); assign p = en ? v : 4'bz; assign seen = p; endmodule
module ports(input clk);
  reg [3:0] n = 0; wire [3:0] b, seen, seen2; wire [7:0] c;
  drv d0(n[0], n, b); drv d1(~n[0], ~n, b);
  io i0(c[3:0], n[1], n, seen); io i1(c[3:0], ~n[1], ~n, seen2); io i2(c[7:4], n[2], n, ); assign c[7] = n[2] ? 1'bz : 1'b1;
  always @(posedge clk) begin n <= n + 1; $display("ports %d %b %b %b %b", n, b, c, seen, seen2); end
endmodule

module strengths(input clk);
  reg [3:0] n = 0; wire a, b, e; wire [1:0] c, cr; supply0 d; supply1 s1; tri1 u; tri0 [3:0] v; wand w1; wor w2; wire hz; wire [70:0] big;
  assign (weak0, supply1) c = 2'b11; assign (supply0, pull1) c = 2'b11; assign (strong0, strong1) c = 0;
  assign (pull0, pull1) a = n[0]; assign (weak0, weak1) a = n[1]; assign b = n[0]; assign (pull0, pull1) b = 1'bx;
  assign (weak0, weak1) e = n[2]; assign (weak1, pull0) e = n[3]; assign (highz0, strong1) hz = n[1];
  assign u = n[0] ? 1'bz : 1'b0; assign v[2:1] = n[1] ? 2'bz1 : 2'b1z; assign w1 = n[0]; assign w1 = n[1]; assign w2 = n[0]; assign w2 = n[2];
  bufif1 (big[0], n[0], n[1]); assign big[70:40] = n; assign big[0] = n[2] ? 1'bz : 1'b0; assign big[41] = 1'b0; pulldown (big[3]); not (big[5], big[6], n[0]);
  always @(posedge clk) begin n <= n + 1; $display("strengths %b %b %b %b %b %b %b %b %b %b %b %b %b", n, a, b, c, d, s1, e, hz, u, v, w1, w2, big); end
endmodule

module csharp_netdrivers_4state(input clk);
  parts p(clk); ports q(clk); strengths s(clk);
  // A forced net still reports the current sources, including X and excluding Z.
  reg left = 1'bx, right = 1'bz;
  wire counted, undriven;
  assign counted = left;
  assign counted = right;
  integer f, total, d0, d1, dx, multi;
  int steps = 0;
  always @(posedge clk) begin
    multi = $countdrivers(counted, f, total, d0, d1, dx);
    case (steps)
      0: begin
        if ({multi,f,total,d0,d1,dx} !== {32'd0,32'd0,32'd1,32'd0,32'd0,32'd1}) $fatal(1, "X and Z");
        force counted = 1'bz;
        right = 1'b1;
      end
      1: begin
        if (counted !== 1'bz || {multi,f,total,d0,d1,dx} !== {32'd1,32'd1,32'd2,32'd0,32'd1,32'd1}) $fatal(1, "force Z");
        force counted = 1'bx;
        left = 1'b1;
      end
      2: begin
        if (counted !== 1'bx || {multi,f,total,d0,d1,dx} !== {32'd1,32'd1,32'd2,32'd0,32'd2,32'd0}) $fatal(1, "force X");
        release counted;
      end
      3: begin
        if (counted !== 1'b1 || f !== 0 || multi !== 1) $fatal(1, "released");
        multi = $countdrivers(counted, , total);
        if (total !== 2) $fatal(1, "optional outputs");
        multi = $countdrivers(undriven, f, total, d0, d1, dx);
        if ({multi,f,total,d0,d1,dx} !== 0) $fatal(1, "undriven");
      end
    endcase
  end
  always @(posedge clk) begin steps <= steps + 1; if (steps == 17) $finish; end
endmodule
