// A combinational ring of many blocks, which settles once one of them takes the input.
module link #(parameter int I = 0)(input logic [9:0] sel, input logic [31:0] in, prev, output logic [31:0] after);
  always_comb begin
    after = prev;
    for (int i = 0; i < 4; i++)
      if (sel == 10'(I)) after[8*i +: 8] = in[8*i +: 8] ^ 8'(I);
  end
endmodule
module t;
  localparam int N = 400;
  logic [9:0] sel = 0;
  logic [31:0] in = 32'h01020304;
  wire [31:0] w[N];
  for (genvar g = 0; g < N; g++) begin : ring
    link #(.I(g)) l(.sel, .in, .prev(w[(g + N - 1) % N]), .after(w[g]));
  end
  // Logic that hands an open array to C code makes the model recalculate everything at once.
  import "DPI-C" function int largeloop_sum(input int x[]);
  int total, from[2] = '{0, 0};
  always_comb total = largeloop_sum(from);
  int same;
  initial begin
    foreach (w[i]) begin
      if (i % 57 != 0) continue;
      sel = 10'(i); in = in + 32'h11111111;
      #1 same = 0;
      for (int k = 0; k < N; k++) if (w[k] == w[i]) same++;
      $display("%0d %h %0d", i, w[(i + 200) % N], same + total);
    end
    $display("LARGELOOP_OK");
    $finish;
  end
endmodule
