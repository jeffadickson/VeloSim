// Verifies live multi-net aliases, split slice drivers, sub-instance aliases,
// and narrow/wide supply0/supply1 pull nets.
module sub(input logic [31:0] cyc);
  wire [31:0] a, b;
  assign a = cyc;
  alias a = b;
endmodule

module t;
  logic [31:0] cyc;
  wire [31:0] a, b;
  wire [7:0] p, q, r;
  wire [31:0] x, y;
  supply0 [1:0] low2;
  supply1 [1:0] high2;
  supply0 [127:0] low128;
  supply1 [127:0] high128;

  alias a = b;
  assign a = cyc;

  alias p = q = r;
  assign q = cyc[7:0];

  alias x = y;
  assign x[15:0] = cyc[15:0];
  assign y[31:16] = cyc[31:16];

  sub s(cyc);

  initial begin
    cyc = 32'h1234_5678;
    #1;
    if (low2 !== 2'b00 || high2 !== 2'b11) $stop;
    if (low128 !== 128'd0 || high128 !== {128{1'b1}}) $stop;
    if (a !== cyc || b !== cyc) $stop;
    if (p !== cyc[7:0] || q !== cyc[7:0] || r !== cyc[7:0]) $stop;
    if (x !== cyc || y !== cyc) $stop;
    if (s.a !== cyc || s.b !== cyc) $stop;

    cyc = 32'ha5a5_5a5a;
    #1;
    if (a !== cyc || b !== cyc) $stop;
    if (p !== cyc[7:0] || q !== cyc[7:0] || r !== cyc[7:0]) $stop;
    if (x !== cyc || y !== cyc) $stop;
    if (s.a !== cyc || s.b !== cyc) $stop;
    $write("ALIAS_LIVE_OK\n");
    $finish;
  end
endmodule
