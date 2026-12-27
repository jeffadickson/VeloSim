// Slices of a row of a fixed array (IEEE 1800-2023 7.4.3), read and stored.
module csharp_rowportions;
  int up[2][4] = '{'{1, 2, 3, 4}, '{5, 6, 7, 8}};
  int down[2][3:0] = '{'{1, 2, 3, 4}, '{5, 6, 7, 8}};
  int deep[2][2][3] = '{'{'{1, 2, 3}, '{4, 5, 6}}, '{'{7, 8, 9}, '{10, 11, 12}}};
  real reals[2][2] = '{'{1.5, 2.5}, '{3.5, 4.5}};
  bit [3:0][7:0] packed_rows[2][2] = '{'{1, 2}, '{32'h01020304, 4}};
  int driven[2][4];
  int r[2], box[1][3], source[2] = '{20, 21};
  real x[2];
  int i = 1;
  bit clk = 0;

  class holder;
    int rows[2][4] = '{'{1, 2, 3, 4}, '{5, 6, 7, 8}};
  endclass
  holder h;

  function automatic int code(int a[2]);
    return a[0] * 100 + a[1];
  endfunction

  assign driven[0][1:2] = source;
  assign driven[1][0:1] = '{3, 4};
  always @(posedge clk) begin
    up[0][1:2] <= source;
    up[i][i+:2] <= up[0][2:3];
  end

  initial begin
    r = up[0][0:1];
    $display("%p %p %0d", r, up[1][2:3], code(up[1][1:2]));
    r = up[i][i+:2];
    $display("%p %0d %0d", r, 7 inside {up[1][2:3]}, 6 inside {up[1][2:3]});
    r = down[1][2:1];
    x = reals[1][0:1];
    $display("%p %p", r, x);
    r = deep[1][0][1:2];
    box = deep[1][1:1];
    $display("%p %p", r, box);
    $display("%h %h", packed_rows[1][0][1:0], packed_rows[1][0][3:2][3]);
    down[0][2:1] = source;
    down[i][i-:2] = '{30, 31};
    $display("%p", down);
    deep[0][0:0] = box;
    $display("%p", deep);
    h = new;
    h.rows[0][1:2] = source;
    h.rows[i][i+:2] = h.rows[0][0:1];
    $display("%p", h.rows);
    #1 $display("%p", driven);
    source = '{40, 41};
    #1 $display("%p", driven);
    clk = 1;
    #1 $display("%p", up);
    $finish;
  end
endmodule
