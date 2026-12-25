// Many equal instances whose logic is spread over small blocks: runs of statements that share one function.
// The copies differ in signals, arrays, constants and in where their inputs come from.
module lane #(parameter int ID = 0) (input logic clk, input logic [15:0] d, input logic [127:0] bus, input logic stop,
                                     output logic [15:0] q, output logic [99:0] row, output logic hit);
  localparam logic [15:0] KEY = 16'(ID * 40503 + 17);
  localparam int AT = (ID * 7) % 112;
  logic [15:0] mem [0:3] = '{default: '0};
  logic [15:0] state = KEY, a, b, c, e, f, sum;
  logic [1:0] place = '0;
  logic [99:0] wide = '0;
  logic signed [15:0] s;
  wire [15:0] part = bus[AT +: 16];
  wire [15:0] next = mem[place + 2'd1];
  wire odd = ^(d ^ KEY);
  assign s = $signed(d) >>> (ID % 5);
  assign f = stop ? next : part ^ 16'(s);
  always_comb begin
    a = d ^ KEY;
    b = part;
    if (a[3:0] == 4'(ID)) b = b + next;
    else if (odd) b = b - 16'(ID);
    case (a[1:0])
      2'd0: c = b;
      2'd1: c = {b[7:0], a[15:8]};
      2'd2: c = mem[a[5:4]];
      default: c = 16'(s) ^ KEY;
    endcase
  end
  always_comb begin
    automatic logic [15:0] t = c;
    for (int i = 0; i < 16; i++) if (part[i]) t = {t[14:0], t[15] ^ a[i]};
    e = t;
  end
  always_comb begin
    row = wide;
    row[a[2:0] * 8 +: 16] = e;
    row[99:84] = row[99:84] ^ f;
  end
  // One long block, so that the text of all lanes together is large enough.
  logic [15:0] m;
  always_comb begin
    automatic logic [15:0] u = e, v = f;
    for (int i = 0; i < 12; i++) begin
      if (u[0]) u = {1'b0, u[15:1]} ^ KEY; else u = {1'b0, u[15:1]} + v;
      case (v[1:0])
        2'd0: v = v + mem[u[3:2]];
        2'd1: v = v ^ {u[7:0], part[15:8]};
        2'd2: v = {v[11:0], v[15:12]} - 16'(ID);
        default: v = ~v + a;
      endcase
      if (u[7:4] == v[3:0]) u = u ^ row[ID % 64 +: 16];
      u[5:2] = u[5:2] + v[9:6];
      v[13:8] = v[13:8] ^ u[6:1];
    end
    m = u ^ v;
  end
  assign sum = m + f + 16'(row[ID % 80 +: 16]);
  assign q = state ^ sum;
  assign hit = state[4:0] == 5'(ID) || (odd && sum[0]);
  always_ff @(posedge clk) begin
    state <= {state[14:0], state[15] ^ state[4]} + sum;
    place <= place + 1;
    mem[place] <= e ^ state;
    wide <= {row[98:0], row[99]};
  end
endmodule

module csharp_sharedruns;
  localparam int N = 128;
  logic clk = 0;
  always #1 clk = ~clk;
  logic [127:0] bus = 128'h0123_4567_89ab_cdef_9e37_79b9_7f4a_7c15;
  logic [15:0] q [0:N-1];
  logic [99:0] row [0:N-1];
  logic [N-1:0] hit;
  logic [31:0] check = '0;
  int cycle = 0;
  for (genvar g = 0; g < N; g++) begin : lanes
    lane #(.ID(g)) one (.clk, .d(bus[(g * 5) % 112 +: 16]), .bus, .stop(cycle[g % 6]), .q(q[g]), .row(row[g]), .hit(hit[g]));
  end
  always_ff @(posedge clk) begin
    automatic logic [31:0] h = check;
    for (int i = 0; i < N; i++) h = {h[30:0], h[31] ^ h[21] ^ h[1]} ^ {q[i], row[i][31:16]} ^ 32'(row[i][99:68]);
    // In some cycles nothing changes for most lanes.
    if (cycle % 7 < 5) bus <= {bus[126:0], bus[127] ^ bus[125] ^ hit[cycle % N]};
    check <= h ^ 32'($countones(hit));
    cycle <= cycle + 1;
    if (cycle == 300) begin
      $display("RUNS %08x %04x %025x", check, q[77], row[100]);
      $finish;
    end
  end
endmodule
