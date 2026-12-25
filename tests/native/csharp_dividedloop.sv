// A large loop in the logic runs only the parts whose inputs changed, until nothing changes. Values cross it from
// block to block, forwards and backwards, through vectors, a wide vector and an array.
module t;
  localparam N = 24;
  logic clk = 0;
  int unsigned r = 32'h1234_5678, sum = 0;
  logic [31:0] v[N + 1];     // Up through the blocks
  logic [31:0] w[N + 1];     // Down
  logic [127:0] wide;
  logic [N-1:0] any, sel;
  assign v[0] = r;
  assign w[N] = {r[7:0], r[31:8]} ^ v[N];
  always_comb begin
    wide = '0;
    for (int i = 0; i < N; i++) wide[i * 5 +: 5] = v[i][4:0] ^ {4'd0, any[i]};
  end
  for (genvar i = 0; i < N; i++) begin : g
    logic [31:0] step;
    always_comb begin
      step = v[i];
      case (r[i % 8 +: 2])
        2'd0: step = v[i] + 32'd7;
        2'd1: step = {v[i][30:0], v[i][31]};
        2'd2: step = v[i] ^ (v[i] >> 3);
        default: if (sel[i]) step = ~v[i];
      endcase
    end
    always_comb v[i + 1] = step + 32'(i);
    always_comb begin
      any[i] = ^step;
      if (i > 0) any[i] = any[i] ^ v[i][3];
      w[i] = w[i + 1] + (any[i] ? 32'd3 : v[i]);
    end
    // Which choice is made depends on blocks further down, but never on itself.
    always_comb sel[i] = i == 0 ? r[9] : any[i - 1] ^ wide[(i - 1) * 5];
  end
  always @(posedge clk) begin
    sum <= {sum[30:0], sum[31]} ^ w[0] ^ 32'(wide[119:88]) ^ v[N];
    r <= {r[30:0], r[31] ^ r[21] ^ r[1] ^ r[0]};
  end
  initial begin
    repeat (500) begin #5 clk = 1; #5 clk = 0; end
    $display("DIVIDEDLOOP %h", sum);
    $finish;
  end
endmodule
