// Subroutines with outputs, static lifetime, $clog2, $onehot and immediate assertions in a four-state model.
module fourcalls(input logic clk);
  int bad = 0, cycle = 0, failed = 0, passed = 0, covered = 0;
  logic [3:0] a = 4'bx01z, b, c, r, low; logic [70:0] wide = 71'h40_0000_0000_0000_0001; logic [3:0] m [4]; logic [1:0] at; wire [3:0] inverted, same; logic [4:0] log; logic hot, hot0; logic signed [7:0] grown;
  task want(input int what, input logic [47:0] got, input logic [47:0] expected);
    if (got !== expected) begin bad++; $display("%0d %b instead of %b", what, got, expected); end
  endtask
  function automatic logic [3:0] both(input logic [3:0] x, output logic [3:0] y, inout logic [3:0] z); y = ~x; z = z + 1; return x; endfunction
  function logic [3:0] kept(input logic [3:0] x); logic [3:0] last; kept = last; last = x; endfunction
  function automatic logic [3:0] flip(input logic [3:0] x); logic [3:0] y; void'(pass(x, y)); return y; endfunction
  function automatic logic pass(input logic [3:0] x, output logic [3:0] y); y = ~x; return 1; endfunction
  task automatic swap(inout logic [3:0] x, inout logic [3:0] y); logic [3:0] t; t = x; x = y; y = t; endtask
  task sometimes(input logic go, output logic [3:0] y, output logic signed [3:0] n); if (go) y = 4'b1z0x; else if (go === 1'bz) return; n = -4'sd2; endtask
  task automatic by_reference(ref logic [3:0] x, const ref logic [3:0] y); x = {y[1:0], x[1:0]}; endtask
  assign inverted = flip(low), same = 4'(both(low, r2, r3));
  logic [3:0] r2, r3; logic [3:0] n1, n2; always_comb begin n2 = 4'd2; n1 = low; swap(n2, n1); end
  always_comb begin log = 5'($clog2(low)); hot = $onehot(low); hot0 = $onehot0(low); end
  always @(posedge clk) begin cycle <= cycle + 1; case (cycle)
    0: begin
      b = 4'd9; c = 4'd1; r = both(a, b, c); want(1, 48'({r, b, c}), 48'b0x01zx10x0010);
      r = both(4'd3, m[2], b); want(2, 48'({r, m[2], m[1], b}), 48'b000111100xxxxxxxx); m[1] = 0;
      at = 2'bx; r = both(4'd3, m[at], c); want(3, 48'({m[2], m[1], c}), 48'b0110000000011);
      r = kept(4'd5); want(4, 48'(r), 48'b0xxxx); r = kept(4'd6); want(5, 48'(r), 48'd5);
      b = 4'bz01x; c = 4'd7; swap(b, c); want(6, 48'({b, c}), 48'b0111z01x); {b, c} = 8'h12; swap(c, b); want(7, 48'({b, c}), 48'h21);
      sometimes(1, b, grown); want(8, 48'({b, grown}), 48'b01z0x11111110); sometimes(0, c, grown); want(9, 48'(c), 48'b01z0x); by_reference(b, a); want(10, 48'(b), 48'b01z0x);
      sometimes(1'bz, {r[0], r[3:1]}, low[1:0]); want(11, 48'(r), 48'b0z0x1); low = 4'd5;
      want(12, 48'($clog2(wide)), 48'd71); want(13, 48'($clog2(wide - 1)), 48'd70); want(14, 48'($clog2(0)), 48'd0); want(15, 48'($clog2(a)), 48'bx); want(16, 48'($clog2(71'd1)), 48'd0);
      want(17, 48'({$onehot(4'b010x), $onehot(4'b0x0z), $onehot0(4'b0x0z), $onehot(wide), $onehot0(wide), $onehot(wide - 1)}), 48'b101001);
      assert (cycle == 0) passed++; else bad++; assert (a == 4'd1) bad++; else failed++; assert (a[2:1] === 2'b01) passed++; assume (1'bz) else failed++; cover (cycle == 0) covered++; cover (a[0]) bad++;
      assert (c !== 0); end
    1: begin want(18, 48'({inverted, same, log, hot, hot0}), {25'd0, 4'b1010, 4'd5, 5'd3, 2'b00}); want(19, 48'({n1, n2}), 48'h25); low = 4'b00x1; end
    2: begin want(20, 48'({inverted, log, hot, hot0}), 48'b011x0xxxxx11); want(21, 48'({passed, failed, covered}), {16'd2, 32'd1}); low = 4'd8; end
    3: begin want(22, 48'({inverted, log, hot, hot0}), 48'b01110001111); if (bad == 0) $display("FOURCALLS_OK"); $finish; end
  endcase end
endmodule
