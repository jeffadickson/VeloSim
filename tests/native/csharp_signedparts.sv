// An expression whose size doesn't depend on its context keeps its own sign (IEEE 1800-2023 11.8.1): r is 7 bits wide and
// s is 8, so r is extended with its sign bit in r + s. Verilator 5.050 prints the same lines.
module t;
  logic signed [6:0] r = -1, q = 7'sh78;
  logic signed [7:0] s = 1;
  logic signed [2:0] k = -3;
  logic c = 1, clk = 0;
  logic [15:0] m[16], x, y;
  logic [31:0] part, other;
  logic [79:0] wide;
  int n = 4, runs = 0;

  function automatic logic [7:0] low(input logic [15:0] v); return v[15:8]; endfunction

  assign x = {(c ? q : 8'sd86), 1'b0};
  always_comb y = {2{(q | 8'sd1)}};
  always @(posedge clk) if (r + s) runs <= runs + 1;

  initial begin
    for (int i = 0; i < 16; i++) m[i] = 16'(i * 3);
    #1 clk = 1;
    #1 $display("parts %h %h %h", x, y, {(q + 8'sd0), 4'h0});
    if (r + s) $display("if");
    while (r + s) begin $display("while"); break; end
    for (int i = 0; (r + s) != 0; i++) begin $display("for"); break; end
    $display("conditions %0d %b %b %b %b %0d", (r + s) ? 1 : 0, !(r + s), (r + s) && c, (r + s) || !c, |(r + s), runs);
    $display("select %h shift %h", m[(k + 4'sd4)], 16'h1 << (k + 4'sd4));
    $display("functions %0d %0d %b %h", $countones(q + 8'sd0), $clog2(q + 8'sd0), $onehot(q + 8'sd0), low(q));
    part = 0; part[4 +: 16] = q;
    other = 0; other[n +: 16] = q;
    $display("stores %h %h", part, other);
    case (r + s) 0: $display("case 0"); default: $display("case %0d", r + s); endcase
    wide = {4{(q + 20'sd0)}};
    $display("wide %h %h", wide, {(q + 70'sd0), 2'b0});
    repeat (r + 8'sd3) $write("again ");
    $display("%h", {<<4{(q + 8'sd0)}});
    $finish;
  end
endmodule
