// Loops over single bits of rows move whole rows.
module t;
  localparam int W = 64;
  typedef logic [4:0][4:0][W-1:0] box_t;
  typedef logic [2:0][6:0] small_t;
  function automatic logic [1599:0] flat(box_t s);
    logic [1599:0] f;
    for (int y = 0; y < 5; y++) for (int x = 0; x < 5; x++) for (int z = 0; z < W; z++) f[W*(5*y+x)+z] = s[x][y][z];
    return f;
  endfunction
  function automatic box_t box(logic [1599:0] f);
    box_t b;
    for (int y = 0; y < 5; y++) for (int x = 0; x < 5; x++) for (int z = W-1; z >= 0; z--) b[x][y][z] = f[W*(5*y+x)+z];
    return b;
  endfunction
  function automatic box_t turned(box_t s);
    box_t b;
    for (int x = 0; x < 5; x++) for (int y = 0; y < 5; y++) for (int z = 0; z < W; z++) b[x][y][z] = s[y][x][63-z] ^ ~s[4-x][y][z];
    return b;
  endfunction
  // Bits that a row doesn't have read as unknown, and those stores do nothing.
  function automatic small_t past(small_t s);
    small_t r = 0;
    for (int x = 0; x < 3; x++) for (int z = 0; z < 6; z++) r[x][z+1] = s[x][z] & s[2-x][6-z];
    return r;
  endfunction
  logic [1599:0] a = 1, b; box_t c, d; small_t e, g; logic [7:4][3:0] h, k; logic [0:3][0:7] m, n;
  always_comb begin b = flat(box(a)); c = box(a); d = turned(c); g = past(e); end
  always_comb for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) k[i+4][j] = h[7-i][j];
  always_comb for (int i = 0; i < 4; i++) for (int j = 0; j < 8; j++) n[i][j] = m[3-i][7-j];
  initial begin for (int i = 0; i < 12; i++) begin
    a = {a[1500:0], a[1599:1501]} ^ (a << 7) ^ 1600'(i * 32'h9e3779b9); e = a[20:0]; h = a[45:30]; m = a[99:68];
    #1 $display("%0d %h %h %h %h %h %h", i, b === a, c[3], d, k, n, g);
    $display("%h", g);
  end $finish; end
endmodule
