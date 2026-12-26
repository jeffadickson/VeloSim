// Concurrent assertions with unknown values. An unknown condition is not true (IEEE 1800-2023 16.6), a clock that goes
// from x to 1 rises, and sampled values are those from before the clock tick (16.5.1).
module t(input clk);
  logic [3:0] n = 0;
  logic a, b;                       // x at the start
  logic [70:0] wide = 0;
  logic gated;
  logic [3:0] late;
  int passed = 0, failed = 0, vacuous_or_passed = 0, covered = 0;
  assign gated = clk & n[0];
  always @(posedge clk) begin
    n <= n + 1;
    case (n)
      2: a <= 1;
      3: b <= 1;
      5: b <= 1'bx;
      7: a <= 1'bz;
      9: begin a <= 0; b <= 0; end
      default: ;
    endcase
    wide <= {wide[69:0], b};
    late <= n;
    $display("%0d: past %b %b, rose %b %b, fell %b, stable %b, changed %b", n, $past(a), $past(n, 2), $rose(a), $rose(b), $fell(a), $stable(b), $changed(b));
    $display("   at %0d a=%b b=%b passed %0d failed %0d implied %0d covered %0d", n, a, b, passed, failed, vacuous_or_passed, covered);
    if (n == 12) $finish;
  end
  always @(posedge clk) if (a) assert property (@(posedge clk) b) else $display("   when a: b is %b at %0d, sampled %b", b, n, $sampled(b));
  assert property (@(posedge clk) a) passed <= passed + 1; else failed <= failed + 1;
  assert property (@(posedge clk) a |=> b) vacuous_or_passed++; else $display("   b doesn't follow a, n was %0d and is %0d, $past(b) %b", $sampled(n), n, $past(b));
  assert property (@(posedge clk) disable iff (n < 5 || a === 1'bz) $past(n) + 4'd1 == n && n != 6) else $display("   order at %0d", $sampled(n));
  cover property (@(posedge clk) a ##1 b ##1 b) covered++;
  assert property (@(posedge gated) n[0]) else $display("   gated at %0d, sampled %0d", n, $sampled(n));
  assert property (@(negedge clk) late + 4'd1 == n) else $display("   negedge, late %b", late);
  assert property (@(posedge clk) $stable(wide[70:4]) or $isunknown(wide)) else $display("   wide %h", wide);
  final $display("implied %0d covered %0d", vacuous_or_passed, covered);
endmodule
