// A ring of logic through 1,200 signals: a settle loop that keeps all their values late compiles, whatever their number.
module t;
  logic open = 0;
  logic [7:0] in = 1;
  for (genvar g = 0; g < 1200; g++) begin : c
    logic [7:0] x;
    wire [7:0] last = c[(g + 1199) % 1200].x;
    wire [7:0] far = c[(g + 600) % 1200].x;
    if (g == 0) always_comb x = open ? last : in;
    else always_comb x = open ? far : last ^ (last[0] ? 8'(g) : in);
  end
  initial begin
    for (int i = 0; i < 4; i++) begin
      #1 $display("%h %h %h %h", c[0].x, c[1].x, c[600].x, c[1199].x);
      in = in * 5 + 2;
    end
    $finish;
  end
endmodule
