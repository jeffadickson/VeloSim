// Arrays that ports and assignments only rename need no copy. Others keep one.
module leaf(input logic [15:0] m [0:63], input logic [5:0] a, output logic [15:0] o);
  assign o = m[a];
endmodule
module middle(input logic [15:0] m [0:63], input logic [5:0] a, output logic [15:0] o);
  leaf u(.*);
endmodule
// The same words under other numbers
module turned(input logic [15:0] m [63:0], input logic [5:0] a, output logic [15:0] o);
  assign o = m[a];
endmodule
module source(input logic [31:0] seed, output logic [31:0] w [0:7]);
  always_comb for (int i = 0; i < 8; i++) w[i] = seed * (i + 3) ^ (seed >> i);
endmodule
// Reads its port in the clock in which the array outside is written at once.
module sampler(input logic clk, input logic [7:0] m [0:3], output logic [7:0] sum);
  initial sum = 0;
  always @(posedge clk) sum <= sum + m[0] + m[1] + m[2] + m[3];
endmodule
module changer(input logic [7:0] in [0:3], output logic [7:0] out [0:3]);
  always_comb begin out = in; out[2] = in[1] + 1; end
endmodule

module csharp_portarrays;
  logic clk = 0;
  logic [31:0] r = 32'hdeadbeef, hash = 0;
  logic [15:0] ram [0:63], o1, o2;
  logic [31:0] w [0:7], x [0:7], y [2:9];
  logic [95:0] wide [0:3], wider [0:3];
  logic [7:0] now [0:3], next [0:3], sum;
  middle one(.m(ram), .a(r[19:14]), .o(o1));
  turned two(.m(ram), .a(r[25:20]), .o(o2));
  source three(.seed(r), .w(w));
  assign x = w;
  assign y = x;
  assign wider = wide;
  sampler four(.clk, .m(now), .sum(sum));
  changer five(.in(now), .out(next));
  initial begin
    foreach (ram[i]) ram[i] = 16'(i * 77);
    foreach (wide[i]) wide[i] = {3{r + i}};
    foreach (now[i]) now[i] = 8'(i);
  end
  always_ff @(posedge clk) begin
    r <= {r[30:0], r[31] ^ r[21] ^ r[1] ^ r[0]};
    ram[r[5:0]] <= r[31:16];
    if (r[3]) wide[r[1:0]] <= {wide[r[2:1]][63:0], r};
  end
  initial begin
    repeat (300) begin
      #5 clk = 1;
      #5 clk = 0;
      now[r[1:0]] = next[r[3:2]] + r[15:8];
      #1 hash = {hash[28:0], hash[31:29]} ^ {o1, o2} ^ x[r[4:2]] ^ y[2 + r[7:5]] ^ wider[r[9:8]][70 -: 32] ^ {next[2], sum, next[1], now[3]};
    end
    $display("ARRAYS %h %h %h", hash, o1 ^ o2, sum);
    $finish;
  end
endmodule
