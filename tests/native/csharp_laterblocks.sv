// References from one generate block to later ones, through nested loops, conditions, instances and interfaces: reading,
// driving, ports, calls. The blocks don't exist yet when such a name is read, so only the source tells an array of blocks
// from an array of bits. The delays need the scheduler, while buses are driven in pieces: the generator once crashed on that.
module network; genvar x, y;
  generate for (y = 0; y < 2; y = y + 1) begin : row
    for (x = 0; x < 3; x = x + 1) begin : col
      wire [4:0] v, w; assign w = 9 + x;
      if (y < 1) begin : l assign v = row[y+1].col[x].w; end else begin : e assign v = 1; end
    end
  end endgenerate
  initial begin #1 $display("%h %h", row[1].col[1].v, row[0].col[2].v); end
endmodule

interface wires_bus; logic [4:0] d; logic r; modport m(output d, input r); endinterface
module wires_leaf #(parameter int P = 1)(input logic [4:0] a, output logic [4:0] y); wire [4:0] k; logic [4:0] mem [2]; assign k = a + P; assign y = k; assign mem[1] = k + 1; assign mem[0] = 2; endmodule
module wires_drv(output logic [4:0] y); assign y = 5'd21; endmodule
module wires; genvar x, y, z;
  // three deep, with if and case blocks on the way, instances and an interface
  generate for (y = 0; y < 3; y = y + 1) begin : row
    for (x = 0; x < 2; x = x + 1) begin : col
      wire [4:0] v, w, p, q, o, fromif, fromcase, d3, part; logic [4:0] arr [3]; wire [4:0] driven, ported, bitsd, ms, ss;
      typedef struct packed {logic [2:0] h; logic [1:0] l;} s_t; s_t rec;
      assign w = 9 + x + 4*y; assign rec = w; assign arr[2] = w + 3;
      if (y > 0) begin : deep logic [4:0] n; assign n = w ^ 5'h1f; end else begin : deep logic [4:0] n; assign n = 7; end
      case (x) 0: begin : cs wire [4:0] c; assign c = 3 + y; end default: begin : cs wire [4:0] c; assign c = 13 + y; end endcase
      for (z = 0; z < 2; z = z + 1) begin : lane wire [4:0] e; assign e = 16 + z + x + y; wires_leaf #(z + 1) u(.a(e)); end
      wires_leaf #(2) u(.a(w), .y(o)); wires_bus b(); assign b.d = w + 1;
      if (y < 2) begin : l
        assign v = row[y+1].col[x].w; assign p = row[y+1].col[x].u.k; assign q = row[y+1].col[x].b.d;
        assign fromif = row[y+1].col[x].deep.n; assign fromcase = row[y+1].col[1-x].cs.c; assign d3 = row[y+1].col[x].lane[1].e + row[y+1].col[x].lane[x].u.k;
        assign part = {row[y+1].col[x].w[3:2], row[y+1].col[x].w[0], row[y+1].col[x].rec.l};
        assign row[y+1].col[x].driven = 5'(y + 20); assign row[y+1].col[x].bitsd[2:0] = 3'(y + 3); assign row[y+1].col[x].bitsd[4:3] = 2'(x + 1);
        wires_drv dd(.y(row[y+1].col[x].ported)); wires_leaf #(1) pp(.a(row[y+1].col[x].arr[2])); assign row[y+1].col[x].b.r = x[0];
        logic [4:0] m; always_comb m = row[y+1].col[x].u.mem[1] + row[y+1].col[x].arr[2]; logic [4:0] s; always @* s = row[y+1].col[x].w | 1; assign ms = m; assign ss = s;
      end else begin : l assign v = 1; end
    end
  end endgenerate
  for (y = 0; y < 2; y++) for (x = 0; x < 2; x++) initial begin #(2 + 2*y + x) $display("%0d %0d: %h %h %h %h %h %h %h", y, x, row[y].col[x].v, row[y].col[x].p, row[y].col[x].q, row[y].col[x].fromif, row[y].col[x].fromcase, row[y].col[x].d3, row[y].col[x].part);
    $display("%h %h %h %h %h %h", row[y+1].col[x].driven, row[y+1].col[x].bitsd, row[y+1].col[x].ported, row[y+1].col[x].b.r, row[y].col[x].ms, row[y].col[x].ss); end
endmodule

interface ports_bus #(parameter int W = 5); logic [W-1:0] d; logic r; modport m(output d, input r); modport s(input d, output r); endinterface
module ports_put #(parameter int P = 1)(ports_bus.m b); assign b.d = P + b.r; endmodule
module ports_get(ports_bus.s b, output logic [4:0] y); assign y = b.d; assign b.r = 1; endmodule
module ports_leaf #(parameter int P = 1)(input logic [4:0] a, output logic [4:0] y); assign y = a + P;
  genvar g, h; generate for (g = 0; g < 2; g++) begin : gg for (h = 0; h < 2; h++) begin : hh logic [4:0] z; assign z = a + 4*g + h + P; end end endgenerate endmodule
module ports_node #(parameter int Y = 0)(input logic clk, output logic [4:0] seen);
  // upwards, to a later block of the module around this one
  if (Y == 0) assign seen = row[Y+1].col[1].w; else assign seen = 5'(Y);
endmodule
module ports; genvar x, y, z;
  typedef struct packed {logic [2:0] h; logic [1:0] l;} s_t; typedef struct {s_t a; int q[2];} u_t;
  logic clk = 0; initial #3 clk = 1;
  generate for (y = 0; y < 2; y = y + 1) begin : row
    wire [4:0] whole;
    for (x = 0; x < 3; x = x + 1) begin : col
      wire [4:0] w, v, e0, e1, e2, e3, e4, e5, got, up; s_t recs [2]; u_t un; logic [4:0] mem [2][2]; logic [1:0][4:0] pk;
      assign w = 9 + x + 4*y; assign recs[0] = w; assign recs[1] = w + 1; assign un.a = w + 2; assign un.q[1] = w + 40; assign un.q[0] = 0;
      assign mem[0][1] = w + 5; assign mem[1][0] = w + 6; assign mem[0][0] = 0; assign mem[1][1] = 0; assign pk[1] = w + 7; assign pk[0] = w;
      ports_leaf #(3) u [1:0] (.a(w), .y()); ports_bus b[2](); ports_bus one(); ports_node #(y) nd(clk, up); logic [4:0] cnt = 0; s_t st [2]; logic [4:0] grid [2][3]; logic [1:0][4:0] pw; int turn = 0; initial begin pw = 0; st[0] = 0; st[1] = 0; foreach (grid[i, j]) grid[i][j] = 0; end
      function automatic logic [4:0] twice(input logic [4:0] i); return 5'(i * 2 + y); endfunction
      if (y < 1) begin
        assign v = row[y+1].col[x].u[1].gg[1].hh[x%2].z;
        assign e0 = row[y+1].col[x].recs[1].h; assign e1 = row[y+1].col[x].un.a.l + row[y+1].col[x].un.q[1];
        assign e2 = row[y+1].col[x].mem[1][0]; assign e3 = row[y+1].col[x].pk[1][3:1]; assign e4 = {row[y+1].col[x].mem[0][1][0], row[y+1].col[2-x].w[x]};
        assign e5 = row[y+1].col[x].twice(5'd3);
        ports_put #(6) pu(row[y+1].col[x].one); ports_get ge(row[y+1].col[x].one, got);
        always_ff @(posedge clk) row[y+1].col[x].cnt <= row[y+1].col[x].cnt + 5'(x + 1);
        always @(posedge clk) begin : wr automatic int i = x; row[y+1].col[x].st[i % 2].h <= 3'(x + 2); row[y+1].col[x].grid[1][i] <= 5'(x + 11); row[y+1].col[x].pw[1][3:1] <= 3'(x + 5); row[y].col[x].turn <= row[y+1].col[x].mem[i % 2][1 - i % 2] + row[y+1].col[x].pk[i % 2]; end
      end else begin assign v = 1; end
      if (x < 2) begin : near assign row[y].col[x+1].b[1].d = 5'(x + 2); end
    end
  end endgenerate
  for (y = 0; y < 2; y++) begin : a for (x = 0; x < 3; x++) begin : c initial begin #(10 + 3*y + x) $display("%0d %0d: %h %h %h %h %h %h %h %h %h %h | %h %h %p %h %0d", y, x, row[y].col[x].v, row[y].col[x].e0, row[y].col[x].e1, row[y].col[x].e2, row[y].col[x].e3, row[y].col[x].e4, row[y].col[x].e5, row[y].col[x].got, row[y].col[x].up, row[y].col[x].cnt, row[y].col[x].st[0], row[y].col[x].st[1], row[y].col[x].grid, row[y].col[x].pw, row[y].col[x].turn); end end end
endmodule

module calls_sub #(parameter int P=0)(); function automatic logic [4:0] twice(input logic [4:0] i, input logic [4:0] j = 5'(P)); return 5'(i * 2 + j); endfunction endmodule
module calls_mid; calls_sub #(3) s(); calls_sub #(4) r[2](); endmodule
interface calls_ifc; int n = 0; task automatic bump(input int by = 2); n += by; endtask endinterface
module calls; genvar x, y;
  generate for (y = 0; y < 2; y++) begin : row for (x = 0; x < 2; x++) begin : col
    logic [7:0] seen = 0; logic [4:0] a, b;
    task automatic mark(input logic [7:0] v = 8'd5, output logic [7:0] o); seen = v + x; o = v + 1; endtask
    if (y == 0) begin : go
      logic [7:0] got; 
      initial begin #(17 + x) row[y+1].col[x].mark(8'(x + 20), got); row[y+1].col[x].mark(.o(got)); row[y+1].col[x].i.bump(); row[y+1].col[x].k[x].bump(7);  row[y+1].col[x].k[x].bump(); #2 $display("%0d %0d", x, got); end
      assign a = row[y+1].col[x].m[1].r[x].twice(5'd2); assign b = row[y+1].col[x].m[0].s.twice(.i(5'd2)) + row[y+1].col[x].m[0].r[1].twice(1, 1);
    end
    calls_mid m[2](); calls_ifc i(); calls_ifc k[2]();
  end end endgenerate
  initial begin #30 $display("%0d %0d %0d %0d", row[1].col[0].seen, row[1].col[1].seen, row[1].col[0].i.n, row[1].col[1].i.n);
   $display("%0d %0d %0d %0d", row[1].col[0].k[0].n, row[1].col[0].k[1].n, row[1].col[1].k[0].n, row[1].col[1].k[1].n);
   $display("%0d %0d %0d %0d", row[0].col[0].a, row[0].col[1].a, row[0].col[0].b, row[0].col[1].b); end
endmodule

module names; genvar x, y; 
  for (y = 0; y < 2; y++) begin : row for (x = 0; x < 2; x++) begin : col
      wire [4:0] w, a, b, c, d; assign w = 5 + x + 2*y;
      if (y == 0) begin assign a = names.row[y+1].col[x].w; assign b = $root.t.n.row[y+1].col[x].w[3:1]; assign c = row[y+1].col[x].in.genblk1[1].z; assign d = row[1].col[x].genblk2.q + row[y+1].col[x].genblk2.genblk1.s; end
      else begin wire [4:0] q; assign q = 3; if (x == 0) begin wire [4:0] s; assign s = 1; end else if (x == 1) begin wire [4:0] s; assign s = 2; end end
      if (x < 5) begin wire [4:0] q; assign q = 7; if (x == 0) begin wire [4:0] s; assign s = 4; end else begin wire [4:0] s; assign s = 9; end end
      names_inner in();
  end end
  initial begin #40 $display("%h %h %h %h", row[0].col[0].a, row[0].col[1].b, row[0].col[1].c, row[0].col[0].d); end
endmodule
module names_inner; for (genvar i = 0; i < 2; i++) begin wire [4:0] z; assign z = 9 + i; end endmodule
module t; network k(); wires w(); ports p(); calls c(); names n(); initial #50 $finish; endmodule
