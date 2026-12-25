// Concatenations of thousands of bits: constants, single bits, parts that straddle words, wide parts and calls with effects
module top;
  localparam int N = 600;
  logic [N-1:0] bits;
  logic [6:0] sevens [0:255];
  logic [99:0] wides [0:15];
  logic [63:0] seed;
  logic [31:0] order = 0;
  int errors = 0;

  wire [1199:0] ones = {
    `define B4(i) bits[i+3], bits[i+2], bits[i+1], bits[i]
    `define B16(i) `B4(i+12), `B4(i+8), `B4(i+4), `B4(i)
    `define B64(i) `B16(i+48), `B16(i+32), `B16(i+16), `B16(i)
    48'h123456789abc, 64'h0, seed, 64'hfedcba9876543210, 320'h5a, 32'd0, seed[31:0], `B16(560), `B16(544), `B16(528), `B16(512),
    `B64(448), `B64(384), `B64(320), `B64(256), `B64(192), `B64(128), `B64(64), `B64(0)};
  `define S4(i) sevens[i+3], sevens[i+2], sevens[i+1], sevens[i]
  `define S16(i) `S4(i+12), `S4(i+8), `S4(i+4), `S4(i)
  `define S64(i) `S16(i+48), `S16(i+32), `S16(i+16), `S16(i)
  wire [1791:0] straddle = {`S64(192), `S64(128), `S64(64), `S64(0)};
  wire [1619:0] mixed = {wides[15], 9'h1ff, wides[14], wides[13], 11'h0, wides[12], wides[11], wides[10], wides[9], wides[8],
                         wides[7], wides[6], wides[5], wides[4], wides[3], wides[2], wides[1], wides[0]};
  wire [2047:0] table_bits = {{4{64'h1111222233334444}}, 64'h0, 64'hffffffffffffffff, 1'b1, 63'h0, 64'h8000000000000001, 1536'h77};
  logic [1279:0] called, streamed;

  function automatic logic [31:0] next();
    order = order + 1;
    return order;
  endfunction

  task check(input logic good, input string what);
    if (!good) begin
      errors++;
      $display("%s", what);
    end
  endtask

  initial begin
    for (int round = 0; round < 4; ++round) begin
      seed = {32'($urandom), 32'($urandom)};
      for (int i = 0; i < N; ++i) bits[i] = 1'($urandom);
      foreach (sevens[i]) sevens[i] = 7'($urandom);
      foreach (wides[i]) wides[i] = {4'($urandom), 32'($urandom), 32'($urandom), 32'($urandom)};
      #1;
      for (int i = 0; i < 576; ++i) if (ones[i] !== bits[i]) errors++;
      check(ones[607:576] === seed[31:0], "seed low");
      check(ones[639:608] === 32'd0, "zero");
      check(ones[959:640] === 320'h5a, "constant");
      check(ones[1023:960] === 64'hfedcba9876543210, "literal");
      check(ones[1087:1024] === seed, "seed");
      check(ones[1151:1088] === 64'h0, "gap");
      check(ones[1199:1152] === 48'h123456789abc, "top");
      foreach (sevens[i]) if (straddle[i*7 +: 7] !== sevens[i]) errors++;
      for (int i = 0; i < 13; ++i) if (mixed[i*100 +: 100] !== wides[i]) errors++;
      check(mixed[1310:1300] === 11'h0, "mixed zero");
      check(mixed[1311 +: 100] === wides[13] && mixed[1411 +: 100] === wides[14], "mixed high");
      check(mixed[1519:1511] === 9'h1ff && mixed[1520 +: 100] === wides[15], "mixed top");
    end
    check(table_bits[1535:0] === 1536'h77 && table_bits[1599:1536] === 64'h8000000000000001 && table_bits[1663:1600] === {1'b1, 63'h0}, "table low");
    check(table_bits[1727:1664] === '1 && table_bits[1791:1728] === '0 && table_bits[2047:1984] === 64'h1111222233334444, "table high");
    called = {next(), next(), 1152'h9, next(), next()};
    check(order == 4 && called[1215:64] === 1152'h9, "calls");
    check(called[31:0] + called[63:32] + called[1247:1216] + called[1279:1248] == 10, "values of calls");
    streamed = {<<8{called[1279:640], seed, 512'h1, seed}};
    check(streamed[1279:1272] === seed[7:0] && streamed[7:0] === called[1279:1272], "stream");
    if (errors == 0) $display("WIDEJOIN_OK");
    else $display("%0d errors", errors);
    $finish;
  end
endmodule
