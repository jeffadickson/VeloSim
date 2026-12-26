// Clocked processes are left out while nothing they read changes, also in a design with forces, with registers whose fields
// have a process each, and with a test bench that asks for its process.
module fields #(parameter int ID = 0) (input logic clk, rst_n, input logic [31:0] in, output logic [31:0] out);
  typedef struct packed { logic [31:0] a; logic [95:0] b; logic [7:0] c; logic [30:0] d; logic e; } storage_t;
  storage_t s, next; logic ready;
  always_comb begin
    next.a = in ^ s.b[31:0]; next.b = {s.b[63:0], s.a + 32'(ID)}; next.c = s.c + in[7:0]; next.d = {s.d[29:0], ^s.a}; next.e = ~s.e;
  end
  assign ready = in[0];
  always_ff @(posedge clk or negedge rst_n) if (!rst_n) s.a <= 32'(ID); else if (ready) s.a <= next.a;
  always_ff @(posedge clk or negedge rst_n) if (!rst_n) s.b <= '1; else if (ready) s.b <= next.b;
  always_ff @(posedge clk or negedge rst_n) if (!rst_n) s.c <= '0; else if (ready) s.c <= next.c;
  always_ff @(posedge clk) if (!rst_n) s.d <= '0; else if (ready) s.d <= next.d; // Another clock, so another group
  always_ff @(posedge clk) if (!rst_n) s.e <= '0; else if (ready) s.e <= next.e;
  // The stages of a pipeline in one vector, two clocks among them, and one stage chosen while it runs
  logic [5:0][89:0] stage;
  for (genvar k = 0; k < 6; k++)
    if (k % 3 == 2) begin always_ff @(posedge clk) if (!rst_n) stage[k] <= '0; else if (ready) stage[k] <= stage[k-1] ^ 90'(s.c); end
    else always_ff @(posedge clk or negedge rst_n) if (!rst_n) stage[k] <= 90'(k); else if (ready) stage[k] <= k == 0 ? {s.a, s.b[57:0]} : stage[k > 0 ? k-1 : 0] + 90'(ID);
  assign out = stage[3'(s.c % 6)][40:9] ^ s.a ^ s.b[95:64] ^ {s.c, 23'h0, s.e} ^ {1'b0, s.d};
endmodule
module gated(input logic clk, en, input logic [31:0] in, output logic [31:0] out);
  logic held; always_latch if (!clk) held = en;
  wire g = clk & held;
  logic [31:0] q = 0; always_ff @(posedge g) q <= {q[30:0], q[31]} + in;
  assign out = q;
endmodule
module t;
  localparam int N = 40;
  logic clk = 0; always #5 clk = ~clk;
  logic rst_n = 0, seen = 0, drop = 0; logic [31:0] sum = 0, all, follow = 1, drawn = 0, fo [0:N-1], go [0:N-1]; int cyc = 0;
  for (genvar i = 0; i < N; i++) begin : u
    logic [31:0] in; assign in = cyc[8:3] == 6'(i) ? {cyc[7:0], 24'h5a5a01} ^ sum & ~32'h1 | 32'h1 : 0;
    fields #(.ID(i)) f(.clk, .rst_n, .in, .out(fo[i]));
    gated g(.clk, .en(in[0]), .in, .out(go[i]));
  end
  always_comb begin all = 0; for (int i = 0; i < N; i++) all = {all[30:0], all[31]} ^ fo[i] ^ go[i]; end
  always_ff @(posedge clk) begin cyc <= cyc + 1; sum <= {sum[30:0], sum[31]} ^ all; follow <= follow + 3; end
  // From clocked processes: a force of a wire and of a clock, and a random number, which needs the process
  always_ff @(posedge clk) if (cyc == 700) force u[7].f.ready = 1'b1; else if (cyc == 760) release u[7].f.ready;
  always_ff @(negedge clk) if (cyc == 900) force u[9].g.g = 1'b0; else if (cyc == 940) force u[9].g.g = 1'b1; else if (cyc == 950) release u[9].g.g;
  always_ff @(posedge clk) if (cyc[5:0] == 1) drawn <= $urandom_range(5, 5);
  process self;
  initial begin
    self = process::self();
    #42 rst_n = 1;
    wait (cyc == 400); force u[3].in = 32'h12345677; // A constant
    repeat (30) @(posedge clk);
    #1 force u[3].in = follow;                       // Follows a register
    repeat (30) @(posedge clk);
    #2 release u[3].in;
    repeat (20) @(posedge clk);
    #1 force rst_n = 0; #21 release rst_n; #3 rst_n = 1;
    #1 force u[5].f.next.c = 8'h11; force u[5].f.ready = 1;
    repeat (9) @(posedge clk);
    #1 release u[5].f.next.c; #4 release u[5].f.ready;
    seen = self != null;
  end
  always @(posedge clk) begin
    if (cyc % 400 == 399) $display("%0d %h", cyc, sum);
    if (cyc == 1300) begin $display("FORCE_GROUPS %h %h %0d %0d", sum, all, seen, drawn); $finish; end
  end
endmodule
