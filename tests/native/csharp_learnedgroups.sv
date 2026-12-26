// Groups of logic that a first model learns and a second one uses. The units also form a ring, which is cut in
// one place. Because of it the model has no second version of its logic, which would do without groups.
module unit_ #(parameter int N = 0) (input logic clk, input logic go, input logic [15:0] a, output logic [15:0] y,
                                 input logic cut, input logic [15:0] ring, output logic [15:0] next);
  logic [15:0] r = 16'(N), s = 0;
  logic [15:0] p, q, x;
  assign p = (a ^ r) + 16'(N * 77);
  always_comb begin
    q = p;
    for (int i = 0; i < 4; i++) if (p[i]) q = {q[14:0], q[15]} ^ 16'(i * 3);
  end
  assign x = q & ~s;
  assign y = x + {8'b0, r[15:8]};
  always_comb begin
    next = cut ? s : ring;
    for (int i = 0; i < 6; i++) if (r[i]) next = {next[12:0], next[15:13]} ^ (s >> i);
  end
  always_ff @(posedge clk) if (go) begin r <= y; s <= p ^ x; end
endmodule
module t;
  localparam int N = 24;
  logic clk = 0; always #5 clk = ~clk;
  int cycle = 0;
  logic [15:0] a [N + 1];
  wire [15:0] ring [N + 1];
  assign ring[0] = ring[N];
  logic [N-1:0] go;
  assign a[0] = 16'(cycle * 13);
  for (genvar i = 0; i < N; i++) begin : u unit_ #(.N(i)) x(.clk, .go(go[i]), .a(a[i]), .y(a[i + 1]),
                                                               .cut(i == cycle / 40 % N), .ring(ring[i]), .next(ring[i + 1])); end
  // The first units run nearly always, the last ones rarely.
  always_comb for (int i = 0; i < N; i++) go[i] = cycle % (i + 1) == 0;
  logic [31:0] sum = 0;
  always @(posedge clk) begin
    cycle <= cycle + 1;
    sum <= {sum[30:0], sum[31]} ^ {a[N], a[N / 2]} ^ {ring[5], ring[20]};
    if (cycle == 600) begin $display("LEARNED_GROUPS %h", sum); $finish; end
  end
endmodule
