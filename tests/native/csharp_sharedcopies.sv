// A port or wire that only copies a signal reads that signal's storage. Its own
// range, sign and name must still apply, and its clock is the same clock.
module leaf(input logic ck, input logic [0:7] d, input logic signed [7:0] s,
            output logic [7:0] q, output logic neg, output logic first);
  always_ff @(posedge ck) q <= d;
  assign neg = s < 0;
  assign first = d[0];
endmodule
module middle(input logic ck2, input logic [15:8] din, output wire [7:0] dout, output logic neg, first);
  wire [7:0] inner;
  leaf u(.ck(ck2), .d(din), .s(din), .q(inner), .neg, .first);
  assign dout = inner;
endmodule
module other(input logic ck3, input logic [7:0] from, output logic [7:0] seen);
  // Reads through a copy on the same edge, so it sees the value from before it.
  always @(posedge ck3) seen <= from;
endmodule
module t;
  logic clk = 0;
  logic [7:0] data = 8'h81;
  wire [7:0] once, seen;
  wire neg, first;
  wire [3:0] low;             // Not the same width: a real assignment
  wire [7:0] twice, bus;
  wire [7:0] fixed, fixed_copy;
  logic [7:0] both;           // Written twice: keeps its storage
  var logic [7:0] kept = 8'h5a;
  wire [7:0] kept_copy;
  int errors = 0;
  middle m(.ck2(clk), .din(data), .dout(once), .neg, .first);
  other o(.ck3(clk), .from(once), .seen);
  assign low = once;
  assign twice = once;
  assign bus[3:0] = twice[7:4];
  assign bus[7:4] = twice[3:0];
  assign fixed = 8'h3c;
  assign fixed_copy = fixed;
  assign kept_copy = kept;
  always_comb begin both = twice; if (neg) both = ~twice; end
  always #5 clk = ~clk;
  function automatic void check(input logic [7:0] got, want, input int line);
    if (got !== want) begin errors++; $display("line %0d: %0h, not %0h", line, got, want); end
  endfunction
  initial begin
    #1 check({7'b0, neg}, 1, `__LINE__); check({7'b0, first}, 1, `__LINE__);
    check(kept_copy, 8'h5a, `__LINE__); check(fixed_copy, 8'h3c, `__LINE__);
    @(negedge clk);
    check(once, 8'h81, `__LINE__); check(seen, 0, `__LINE__); check(bus, 8'h18, `__LINE__);
    check(both, 8'h7e, `__LINE__); check({4'b0, low}, 1, `__LINE__);
    data = 8'h12; kept = 8'h01;
    #1 check({7'b0, neg}, 0, `__LINE__); check({7'b0, first}, 0, `__LINE__); check(kept_copy, 1, `__LINE__);
    check(both, 8'h81, `__LINE__); check(m.u.d, 8'h12, `__LINE__);
    @(negedge clk);
    check(seen, 8'h81, `__LINE__); check(m.dout, 8'h12, `__LINE__); check(m.inner, 8'h12, `__LINE__);
    if (errors == 0) $display("SHARED_OK");
    $finish;
  end
endmodule
