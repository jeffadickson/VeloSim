// Arrays inside structures of interfaces, child instances and objects, elements of packed
// arrays there, and continuous assignments of such an array (IEEE 1800-2023 7.2, 23.6, 25.3).
typedef struct {
  logic [7:0] b[4];
  logic p;
} payload;
typedef struct packed {
  logic [7:0] x;
  logic [3:0][7:0] y;
} lanes;

interface bus;
  payload q;
  lanes k;
  logic [3:0][7:0] w;
  logic [7:0] arr[4];
  modport side(input k, w, inout q);
endinterface

module child;
  payload q, z[2];
  lanes k;
endmodule

module user_of(bus.side b, output logic [7:0] seen, output int total);
  assign seen = b.k.y[2];
  always_comb total = b.q.b[0] + b.q.b[1] + b.w[1];
endmodule

module csharp_instancefields;
  typedef struct {
    int v[4];
    int m[2][2];
  } record;
  class box;
    record r, ra[2];
  endclass

  bus bi();
  child u();
  logic [7:0] seen;
  int total, i = 1;
  user_of o(bi, seen, total);
  box h;
  record s, rows[2];
  int whole[4], row[2];
  wire int net[4];
  assign whole = s.v;
  assign net = s.v;
  assign row = s.m[i];

  task check(input string got, input string expected, input int line);
    if (got != expected) $fatal(1, "line %0d: %s, not %s", line, got, expected);
  endtask

  initial begin
    bi.q.b = '{1, 2, 3, 4};
    bi.q.p = 1;
    bi.q.b[2] = 9;
    bi.q.b[i] = 5;
    bi.arr = '{1, 2, 3, 4};
    bi.arr[1] = 7;
    check($sformatf("%0d %0d %0d %0d %0d", bi.q.b[0], bi.q.b[1], bi.q.b[2], bi.q.p, bi.arr[i]), "1 5 9 1 7", `__LINE__);
    bi.k = 0;
    bi.k.y[2] = 8'h55;
    bi.k.y[i][3:0] = 6;
    bi.w = 0;
    bi.w[1] = 8'h66;
    check($sformatf("%h %h %h", bi.k, bi.k.y[2], bi.w), "0000550600 55 00006600", `__LINE__);
    #1 check($sformatf("%h %0d", seen, total), "55 108", `__LINE__);

    u.q.b = '{1, 2, 3, 4};
    u.q.b[2] = 9;
    u.z[1].b = u.q.b;
    u.z[i].b[3] = 5;
    u.k = 0;
    u.k.y[1] = 8'h88;
    check($sformatf("%0d %0d %0d %h", u.q.b[2], u.z[1].b[2], u.z[1].b[3], u.k), "9 9 5 0000008800", `__LINE__);

    h = new;
    s.v = '{5, 6, 7, 8};
    s.m = '{'{1, 2}, '{3, 4}};
    h.r.v = s.v;
    h.r.v[1] = 3;
    rows[1].v = '{1, 2, 3, 4};
    h.ra[1] = rows[i];
    h.ra[0].v = h.r.v;
    check($sformatf("%0d %0d %0d %0d", h.r.v[1], h.r.v[3], h.ra[i].v[2], h.ra[0].v[1]), "3 8 3 3", `__LINE__);
    #1 check($sformatf("%0d %0d %0d %0d", whole[3], net[0], row[0], row[1]), "8 5 3 4", `__LINE__);
    s.v[2] = 1;
    i = 0;
    #1 check($sformatf("%0d %0d %0d %0d", whole[2], net[2], row[0], row[1]), "1 1 1 2", `__LINE__);
    $display("INSTANCE_FIELDS_OK");
    $finish;
  end
endmodule
