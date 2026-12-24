// A wire that one statement reads is computed there and has no storage. The value must keep its
// width and sign, and wires that something else can see must stay.
module sub(input logic [7:0] in, output logic [7:0] out);
  wire [7:0] gone_chain1 = in + 8'd1;
  wire [7:0] kept_chain2 = gone_chain1 ^ 8'h0f;
  assign out = kept_chain2;
endmodule
module t;
  logic clk = 0;
  logic [7:0] a = 8'hf0, b = 8'h20;
  logic [3:0] i = 3;
  logic [7:0] mem[4] = '{8'h11, 8'h22, 8'h33, 8'h44};
  int errors = 0;
  // The sum is cut to eight bits before it is widened again.
  wire [7:0] gone_sum = a + b;
  wire [15:0] wide = {8'h0, gone_sum} << 1;
  wire signed [3:0] gone_neg = a[7:4];
  wire signed [15:0] ext = 16'(gone_neg);
  wire [7:0] gone_elem = mem[i[1:0]];
  wire [7:0] elem = ~gone_elem;
  wire [7:0] chained;
  sub u(.in(b), .out(chained));
  // Read in a branch only.
  wire [7:0] gone_branch = a / b;
  logic [7:0] branch;
  always_comb if (i[0]) branch = gone_branch; else branch = 8'hee;
  // Read twice, in a loop, by a function, by a process, on an edge and by a path from outside.
  wire [7:0] twice = a - b;
  wire [7:0] both = twice & ~(twice >> 4);
  wire [7:0] in_loop = a ^ b;
  logic [3:0] ones;
  always_comb begin ones = 0; for (int k = 0; k < 8; k++) ones += 4'(in_loop[k]); end
  wire [7:0] by_function = a | b;
  function automatic logic [7:0] peek(input logic x); return x ? by_function : 8'h0; endfunction
  wire [7:0] called = peek(clk | 1'b1);
  wire [7:0] by_process = a & b;
  logic [7:0] stored = 0;
  always_ff @(posedge clk) stored <= by_process;
  wire gated = clk & i[0];
  int ticks = 0;
  always @(posedge gated) ticks++;
  wire [7:0] outside = a + 8'd3;
  wire [7:0] outside2 = outside + 8'd1;
  // Values that depend on each other must settle.
  logic sel = 0;
  wire [7:0] ring1 = sel ? a : ring2 + 8'd1;
  wire [7:0] ring2 = sel ? ring1 + 8'd1 : b;
  // `always @*` waits for a change of what it reads.
  wire [7:0] star_in = a + 8'd7;
  logic [7:0] star;
  always @* star = star_in;
  // A block that writes a variable twice sees only its last value through a wire.
  logic [7:0] often, through, last;
  wire [7:0] shown = often + 8'd1;
  always_comb begin
    often = 0;
    through = shown;
    often = a;
    last = often;
  end
  always #5 clk = ~clk;
  function automatic void check(input logic [15:0] got, want, input int line);
    if (got !== want) begin errors++; $display("line %0d: %0h, not %0h", line, got, want); end
  endfunction
  task automatic check_all;
    check(wide, 16'(8'(a + b)) << 1, `__LINE__);
    check(ext, {{12{a[7]}}, a[7:4]}, `__LINE__);
    check(16'(elem), 16'(8'(~mem[i[1:0]])), `__LINE__);
    check(16'(chained), 16'(8'(b + 8'd1) ^ 8'h0f), `__LINE__);
    check(16'(branch), i[0] ? 16'(a / b) : 16'hee, `__LINE__);
    check(16'(both), 16'(8'(a - b) & ~(8'(a - b) >> 4)), `__LINE__);
    check(16'(ones), 16'($countones(a ^ b)), `__LINE__);
    check(16'(called), 16'(a | b), `__LINE__);
    check(16'(t.outside), 16'(8'(a + 8'd3)), `__LINE__);
    check(16'(outside2), 16'(8'(a + 8'd4)), `__LINE__);
    check(16'(ring1), sel ? 16'(a) : 16'(8'(b + 8'd1)), `__LINE__);
    check(16'(ring2), sel ? 16'(8'(a + 8'd1)) : 16'(b), `__LINE__);
    check(16'(through), 16'(8'(a + 8'd1)), `__LINE__);
    check(16'(last), 16'(a), `__LINE__);
    check(16'(star), 16'(8'(a + 8'd7)), `__LINE__);
  endtask
  initial begin
    #1 check_all;
    @(negedge clk) check(16'(stored), 16'h20, `__LINE__); check(16'(ticks), 1, `__LINE__);
    for (int n = 0; n < 40; n++) begin
      a = 8'(a * 5 + 8'd77); b = 8'(b + 8'd45) | 8'd1; i = i + 4'd1; sel = n[1]; mem[n % 4] = 8'(n * 37);
      #1 check_all;
      @(negedge clk) check(16'(stored), 16'(a & b), `__LINE__);
      check_all;
    end
    check(16'(ticks), 21, `__LINE__);
    if (errors == 0) $display("FOLDED_OK");
    $finish;
  end
endmodule
