// The blocks of a large loop and clocked processes drive different bits of the same vectors. An input changes after the
// processes have run and before their updates, so the loop runs in between and must keep what they have scheduled.
module t;
  localparam N = 24;
  logic clk = 0, half = 0;
  int unsigned r = 32'h1234_5678, sum = 0, late = 0, kick = 32'h89ab_cdef;
  logic [31:0] v[N + 1];     // Up through the blocks
  logic [31:0] w[N + 1];     // Down
  logic [N-1:0] any;
  logic [127:0] wide;
  logic [4*N-1:0] bus;       // Of each four bits the loop drives two and a register one
  assign v[0] = r ^ kick;
  assign w[N] = {r[7:0], r[31:8]} ^ v[N];
  always_comb begin
    wide = '0;
    for (int i = 0; i < N; i++) wide[i * 5 +: 5] = v[i][4:0] ^ {3'd0, bus[4 * i + 2], any[i]};
  end
  for (genvar i = 0; i < N; i++) begin : g
    logic [31:0] step;
    logic [2:0] own;         // Bit 1 is a register
    always_comb begin
      step = v[i];
      case (r[i % 8 +: 2])
        2'd0: step = v[i] + {31'd0, bus[4 * i + 2]};
        2'd1: step = {v[i][30:0], v[i][31]} ^ {29'd0, own};
        2'd2: step = v[i] ^ (v[i] >> 3);
        default: if (bus[4 * i]) step = ~v[i];
      endcase
    end
    always_comb v[i + 1] = step + 32'(i);
    always_comb begin
      any[i] = ^step ^ bus[4 * i + 2];
      w[i] = w[i + 1] + (any[i] ? 32'd3 : v[i]);
    end
    // Which choice is made depends on blocks further down, but never on itself.
    assign bus[4 * i] = i == 0 ? r[9] : any[i - 1] ^ bus[4 * (i - 1) + 2] ^ wide[(i - 1) * 5];
    assign bus[4 * i + 1] = any[i] ^ own[1];
    assign bus[4 * i + 3] = 1'b0;
    always_ff @(posedge clk) bus[4 * i + 2] <= w[i][5] ^ bus[4 * i + 1];
    assign own[0] = i == 0 ? r[3] : any[i - 1];
    assign own[2] = v[i][7];
    if (i % 2 == 0) begin : first always_ff @(posedge clk) own[1] <= w[i][9]; end
    else begin : second always_ff @(posedge half) own[1] <= w[i][11] ^ own[2]; end
  end
  always @(posedge clk) half = ~half;
  always @(clk) if (clk) #0 kick = {kick[30:0], kick[31] ^ kick[21] ^ kick[1] ^ kick[0]};
  always @(posedge half) late <= {late[30:0], late[31]} ^ w[3] ^ 32'(bus >> 40);
  always @(posedge clk) begin
    sum <= {sum[30:0], sum[31]} ^ w[0] ^ 32'(bus >> 60) ^ bus[31:0] ^ v[N];
    r <= {r[30:0], r[31] ^ r[21] ^ r[1] ^ r[0]};
  end
  initial begin
    repeat (500) begin #5 clk = 1; #5 clk = 0; end
    $display("PARTLYLOOP %h %h", sum, late);
    $finish;
  end
endmodule
