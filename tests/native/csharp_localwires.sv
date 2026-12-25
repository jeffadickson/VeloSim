// A wire that only one block of settled logic uses is a local variable there. Values that must
// survive until the next run, such as those of latches, keep their storage.
module t;
  logic clk = 0;
  logic [7:0] a = 8'h3c, b = 8'h51;
  logic en = 1;
  logic [2:0] sel = 0;
  int errors = 0;
  // Read twice, so not folded into one reader.
  wire [7:0] lw_sum = a + b;
  wire [7:0] mix = (lw_sum << 1) ^ (lw_sum >> 3);
  // Written in parts; bits 4 and 5 have no driver.
  logic [7:0] lw_parts;
  assign lw_parts[3:0] = a[7:4];
  assign lw_parts[7:6] = b[1:0];
  wire [7:0] parts = lw_parts ^ {lw_parts[3:0], 4'h0};
  // Wider than a machine word, whole and in parts.
  wire [99:0] lw_wide = {a, b, 76'h0, a};
  wire [7:0] wide = lw_wide[99:92] ^ lw_wide[7:0] ^ lw_wide[91:84];
  wire [129:0] lw_wide_parts;
  assign lw_wide_parts[64:0] = {b[0], 56'h0, a};
  assign lw_wide_parts[129:65] = {a, 49'h0, b};
  wire [8:0] wide_parts = lw_wide_parts[64:56] + lw_wide_parts[73:65] + 9'(lw_wide_parts[129:122]);
  // A default, then branches and a loop.
  logic [7:0] lw_default, branches;
  always_comb begin
    lw_default = 8'h10;
    if (sel[0]) lw_default = a; else if (sel[1]) lw_default[3:0] = b[3:0];
    for (int k = 0; k < 3; k++) if (sel[k]) lw_default += 8'(k);
    branches = lw_default ^ {lw_default[0], 7'h0};
  end
  // Latches: written in some branches only, whole or in part.
  logic [7:0] latch, latch_part, latch_case, held;
  always_latch if (en) latch = a;
  always_latch if (en) latch_part[7:4] = b[3:0];
  always_latch case (sel) 3'd1: latch_case = a; 3'd2: latch_case = b; default: ; endcase
  assign held = (latch ^ latch_part) + (latch_case ^ (latch >> 1));
  logic [7:0] bits = 0;
  always_comb bits[sel] = a[0]; // The other bits keep their values
  wire [7:0] bits_twice = bits ^ (bits << 1);
  logic [7:0] want_latch, want_part = 0, want_case = 0, want_bits = 0;
  always #5 clk = ~clk;
  function automatic void check(input logic [15:0] got, want, input int line);
    if (got !== want) begin errors++; $display("line %0d: %0h, not %0h", line, got, want); end
  endfunction
  task automatic check_all;
    logic [7:0] s, p, d, h;
    s = a + b;
    check(16'(mix), 16'(8'(s << 1) ^ (s >> 3)), `__LINE__);
    p = {b[1:0], 2'b0, a[7:4]};
    check(16'(parts), 16'(p ^ {p[3:0], 4'h0}), `__LINE__);
    check(16'(wide), 16'(b), `__LINE__);
    check(16'(wide_parts), 16'(9'({b[0], 8'h0} + 9'(b) + 9'(a))), `__LINE__);
    d = 8'h10;
    if (sel[0]) d = a; else if (sel[1]) d[3:0] = b[3:0];
    if (sel[1]) d += 8'd1;
    if (sel[2]) d += 8'd2;
    check(16'(branches), 16'(d ^ {d[0], 7'h0}), `__LINE__);
    if (en) begin want_latch = a; want_part[7:4] = b[3:0]; end
    if (sel == 1) want_case = a; else if (sel == 2) want_case = b;
    h = (want_latch ^ want_part) + (want_case ^ (want_latch >> 1));
    check(16'(held), 16'(h), `__LINE__);
    want_bits[sel] = a[0];
    check(16'(bits_twice), 16'(8'(want_bits ^ (want_bits << 1))), `__LINE__);
  endtask
  initial begin
    #1 check_all;
    for (int n = 0; n < 60; n++) begin
      @(negedge clk);
      // Change one thing at a time, so that some logic runs and some doesn't.
      case (n % 4)
        0: a = 8'(a * 5 + 8'd77);
        1: b = 8'(b * 3 + 8'd11);
        2: en = ~en;
        3: sel = sel + 3'd1;
      endcase
      #1 check_all;
    end
    if (errors == 0) $display("LOCAL_OK");
    $finish;
  end
endmodule
