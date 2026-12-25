// Short loops that read and write parts of wide vectors at places given by the loop index.
module csharp_partloops;
  logic clk = 0;
  logic [31:0] seed = 32'h1234_5678;
  logic [4:0] ra, rb, wa;
  logic we;
  logic [31:1][31:0] file;
  logic [991:0] flat, next;
  logic [31:0] a, b;
  logic [99:0] odd;
  logic [255:0] grid, turned;
  logic [31:0] hash = 0, mark = 0;

  // A register file as a flat vector, read and written with one-hot selects.
  always_comb begin
    a = '0;
    b = '0;
    for (int i = 1; i < 32; i++) begin
      a |= {32{ra == 5'(i)}} & flat[(i - 1) * 32 +: 32];
      b |= {32{rb == 5'(i)}} & file[i];
    end
  end
  always_comb begin
    next = flat;
    for (int i = 31; i >= 1; i--)
      if (we && wa == 5'(i)) next[(i - 1) * 32 +: 32] = seed ^ a;
  end
  // Parts across word boundaries, and some past the end.
  always_comb begin
    odd = '0;
    for (int i = 0; i < 12; i++) odd[i * 9 +: 7] = flat[i * 37 + 5 +: 7] ^ 7'(i);
  end
  // Nested loops
  always_comb begin
    turned = '0;
    for (int r = 0; r < 8; r++)
      for (int c = 0; c < 8; c++)
        turned[(c * 8 + r) * 4 +: 4] = grid[(r * 8 + c) * 4 +: 4];
  end

  // A round robin arbiter: nested loops with a variable of their own.
  logic [4:0][2:0] want, last, grant;
  logic [4:0] granted, taken, empty;
  assign want = flat[14:0];
  assign empty = seed[27:23];
  always_comb begin
    taken = '0;
    for (int o = 0; o < 5; o++) begin
      granted[o] = 0;
      grant[o] = '0;
      for (int k = 1; k <= 5; k++) begin
        automatic int i = (int'(last[o]) + k) % 5;
        if (!granted[o] && !empty[i] && int'(want[i]) == o) begin granted[o] = 1; grant[o] = 3'(i); end
      end
      if (granted[o]) taken[grant[o]] = 1;
    end
  end

  always_ff @(posedge clk) begin
    for (int o = 0; o < 5; o++) if (granted[o]) last[o] <= grant[o];
    seed <= {seed[30:0], seed[31] ^ seed[21] ^ seed[1] ^ seed[0]};
    flat <= next;
    for (int i = 1; i < 32; i++) if (we && wa == 5'(i)) file[i] <= seed + b;
    grid <= {turned[223:0], a ^ b};
    // An early exit keeps the loop a loop.
    for (int i = 0; i < 31; i++) begin
      if (flat[i * 32 +: 8] == seed[7:0]) break;
      mark[i] <= mark[i] ^ flat[i * 32 + 3];
    end
    hash <= {hash[26:0], hash[31:27]} ^ a ^ b ^ odd[31:0] ^ odd[99:68] ^ turned[95:64] ^ {grant, taken, granted, 7'b0};
  end
  assign ra = seed[4:0];
  assign rb = seed[9:5];
  assign wa = seed[14:10];
  assign we = seed[20] | seed[3];

  initial begin
    flat = '0;
    file = '0;
    grid = '0;
    last = '0;
    for (int n = 0; n < 2000; n++) begin
      #1 clk = 1;
      #1 clk = 0;
    end
    $display("PARTS %08x %08x %08x %08x", hash, mark, ^flat ? a : b, turned[191:160]);
    $finish;
  end
endmodule
