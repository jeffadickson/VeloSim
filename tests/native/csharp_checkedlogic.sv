// Combinational logic that asserts or calls C code runs only when what it reads changes, like all other logic. What the
// C code returns and stores into its arguments reaches the readers.
module unit #(parameter int I = 0)(input logic [31:0] a, b, output logic [31:0] y, output logic [95:0] wide, output logic odd);
  import "DPI-C" function int mix(input int x, input int y);
  import "DPI-C" function void spread(input int x, output bit [95:0] w, inout int kept);
  int kept;
  function automatic logic [31:0] checked(input logic [31:0] v);
    assert (v != 32'hdead0000 + I) else $display("unit %0d saw %h", I, v);
    return v ^ 32'(I);
  endfunction
  always_comb begin
    y = mix(a, checked(b));
    kept = a + I;
    spread(y, wide, kept);
    odd = kept[0];
    assert (wide[31:0] == y) else $error("wrong copy");
  end
endmodule
module t;
  localparam int N = 6;
  logic clk = 0; int cyc = 0, bad = 0, idle = 0;
  logic [31:0] a[N], b[N]; wire [31:0] y[N], next[N]; wire [95:0] wide[N]; wire odd[N];
  for (genvar g = 0; g < N; g++) begin : units
    // The second half works on what the first half made.
    unit #(.I(g)) u(.a(a[g]), .b(g < N / 2 ? b[g] : y[g - N / 2]), .y(y[g]), .wide(wide[g]), .odd(odd[g]));
    assign next[g] = y[g] + 32'(odd[g]);
  end
  function automatic logic [31:0] expected_y(input logic [31:0] x, z); return x * 3 + (z ^ (z >> 7)); endfunction
  always #5 clk = ~clk;
  always @(posedge clk) begin
    cyc <= cyc + 1; idle <= idle + 3; // In most cycles nothing else moves
    if (cyc % 4 == 0) a[cyc / 4 % N] <= a[cyc / 4 % N] * 32'd1664525 + 32'd1013904223;
    if (cyc % 7 == 0) b[cyc / 7 % N] <= b[cyc / 7 % N] ^ 32'(cyc * 77);
    if (cyc == 50) b[1] <= 32'hdead0001;
    if (cyc == 51) b[1] <= 5;
  end
  always @(negedge clk) for (int i = 0; i < N; i++) begin
    automatic logic [31:0] in = i < N / 2 ? b[i] : y[i - N / 2], out = expected_y(a[i], in ^ 32'(i)), k = a[i] + i + out;
    if (y[i] !== out || wide[i] !== {~out, out + 32'd1, out} || odd[i] !== k[0] || next[i] !== out + 32'(k[0])) bad++;
  end
  initial begin
    foreach (a[i]) begin a[i] = i * 11; b[i] = i; end
    #3000 $display("%0d cycles, %0d wrong, %h %h", cyc, bad, y[2], y[5]);
    $finish;
  end
endmodule
