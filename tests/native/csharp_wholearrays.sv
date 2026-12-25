// Arrays that a clock rewrites as a whole, usually from a next state that is mostly the old one. Elements stored before and
// after that, axes in the other direction, rows and wide elements follow the same rules.
module t;
  logic clk = 0; always #5 clk = ~clk;
  logic [31:0] r = 32'hdeadbeef, sum = 0; int cyc = 0;
  logic [31:0] q [0:63], d [0:63];
  logic signed [6:0] sq [0:9], sd [9:0];       // Declared the other way round
  logic [7:0] grid [0:3][0:4], gnext [0:3][0:4];
  logic [99:0] wide [0:5], wnext [0:5];
  logic [15:0] mix [0:15], other [0:15];
  wire [31:0] seen = q[r[5:0]] ^ q[7];
  wire [7:0] corner = grid[3][4] + grid[0][0];
  always_comb begin d = q; if (cyc[2:0] == 3) d[r[11:6]] = r; end
  always_comb begin foreach (sd[i]) sd[i] = sq[i] - 7'(i); gnext = grid; gnext[r[1:0]][cyc % 5] = r[15:8]; end
  always_comb begin wnext = wide; wnext[cyc % 6] = {r, r, r, 4'(cyc)}; end
  initial begin
    foreach (q[i]) q[i] = i * 3;
    foreach (sq[i]) sq[i] = 7'(i);
    foreach (grid[i, j]) grid[i][j] = 8'(i * 16 + j);
    foreach (wide[i]) wide[i] = 100'(i);
    foreach (mix[i]) begin mix[i] = 16'(i); other[i] = 16'(100 + i); end
  end
  always_ff @(posedge clk) begin
    q <= d;
    sq <= sd;
    grid <= gnext;
    wide <= wnext;
    if (cyc[1:0] == 1) mix[r[3:0]] <= 16'h1111;  // Lost if the whole array follows
    if (cyc[3:0] == 5) mix <= other;
    if (cyc[1:0] != 2) mix[r[7:4]] <= r[31:16];  // Wins over it
    if (cyc[4:0] == 9) other <= mix;             // The old values
    cyc <= cyc + 1;
    r <= {r[30:0], r[31] ^ r[21] ^ r[1] ^ r[0]};
    sum <= {sum[30:0], sum[31]} ^ seen ^ {24'b0, corner} ^ {25'b0, sq[r[2:0]]} ^ wide[cyc % 6][63:32] ^ {mix[r[19:16]], other[r[23:20]]};
    if (cyc == 300) begin $display("WHOLE_ARRAYS %h %h %h", sum, q[r[5:0]], mix[3]); $finish; end
  end
endmodule
