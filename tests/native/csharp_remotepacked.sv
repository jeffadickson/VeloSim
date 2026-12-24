// Members and elements of packed arrays of structures declared in other instances.
typedef struct packed { logic valid; logic signed [3:0] tag; } head_t;
typedef struct packed { head_t head; logic [7:0] data; } item_t;

module lanes #(parameter int N = 2, K = 0);
  item_t [N-1:0] down;
  item_t [0:1] up;
  logic [1:0][7:0] pair;
  logic [2:1][3:0] shifted;
  item_t single;
  item_t unpacked[2];
  assign shifted = 8'hA5;
  assign pair = 16'h1234 + 16'(K);
  for (genvar i = 0; i < N; i++) assign down[i] = 13'(16'h1234 + i * 16'h100 + K);
  initial begin
    up[0] = 13'h1abc;
    up[1] = 13'h0def;
    single = 13'h1fff;
    unpacked[0] = 13'h1e01;
    unpacked[1] = 13'h0b02;
  end
endmodule

module middle;
  lanes #(3, 1) one();
  lanes #(2, 2) many[2]();
endmodule

module t;
  lanes #(.N(2)) u();
  middle m();
  lanes w();
  int k;
  initial begin
    #1;
    if (u.down[0].head.tag !== 4'h2 || u.down[1].head.tag !== 4'h3 || u.down[1].data !== 8'h34) $fatal(1, "down");
    if (u.pair[1] !== 8'h12 || u.pair[0] !== 8'h34 || u.shifted[2] !== 4'hA || u.shifted[1] !== 4'h5) $fatal(1, "axes");
    if (m.one.down[2] !== 13'h1435 || m.one.down[2].data !== 8'h35 || m.many[1].down[1].data !== 8'h36) $fatal(1, "path");
    if (u.up[0].data !== 8'hbc || u.up[1].data !== 8'hef || u.up[1].head.tag >= 0) $fatal(1, "ascending or sign");
    if (u.single.data !== 8'hff || u.unpacked[1].data !== 8'h02) $fatal(1, "unchanged forms");
    k = 1;
    if (u.down[k].data !== 8'h34 || u.up[k].head.tag !== 4'hd) $fatal(1, "variable index");
    w.up[1].data = 8'h77;
    w.up[0].head.tag = 4'h9;
    w.up[k].head.valid = 1;
    if (w.up !== {13'h19bc, 13'h1d77}) $fatal(1, "write %h", w.up);
    $display("REMOTE_PACKED_OK");
    $finish;
  end
endmodule
