// Vectors and nets whose bits depend on other bits of the same vector (IEEE 1800-2023 10.3), and
// packed arrays of a type parameter that several processes fill, one element each.
typedef struct packed {
  logic [67:0] d;
  logic v;
} entry;

module fill #(parameter type T = logic) (input logic [7:0] a, output T [3:0] y);
  for (genvar k = 0; k < 4; k++) begin : g
    always_comb begin
      y[k] = '0;
      y[k].d = 68'(a) + 68'(k) * 68'd16;
    end
  end
endmodule

module tree #(parameter type T = logic) (input T [3:0] in, input logic [1:0] pick, output T out);
  T [2:0] node;
  assign node[0] = pick[1] ? node[2] : node[1];
  assign node[1] = pick[0] ? in[1] : in[0];
  assign node[2] = pick[0] ? in[3] : in[2];
  assign out = node[0];
endmodule

module csharp_selffeeding;
  logic [3:0] n = 0;
  logic en = 1;
  entry [3:0][3:0] rows, columns;
  entry [3:0] out;
  for (genvar i = 0; i < 4; i++) begin : g
    fill #(entry) f(.a(8'(n) + 8'(i)), .y(rows[i]));
    for (genvar j = 0; j < 4; j++) assign columns[j][i] = rows[i][j];
    tree #(entry) t(.in(columns[i]), .pick(n[1:0]), .out(out[i]));
  end

  // One assignment that has to run several times.
  wire [3:0] chain;
  assign {chain[0], chain[1], chain[2], chain[3]} = {chain[1], chain[2], chain[3], n[0]};
  logic [2:0][79:0] sums;
  assign {sums[0], sums[1], sums[2]} = {sums[1] + 80'd1, sums[2] + 80'd1, 76'b0, n};
  int steps[4];
  assign steps = '{steps[1] + 1, steps[2] + 1, steps[3] + 1, int'(n)};

  // The same through nets that can be left without a driver.
  wire [3:0] pad = en ? n : 4'bz;
  wire [2:0][3:0] narrow;
  assign narrow[0] = n[0] ? narrow[2] : narrow[1];
  assign narrow[1] = pad;
  assign narrow[2] = ~n;
  wire [2:0][79:0] wide;
  assign wide[0] = wide[1] + 80'd1;
  assign wide[1] = wide[2] + 80'd1;
  assign wide[2] = en ? {76'b0, n} : 'z;
  wire [1:0] shared;
  assign shared = en ? {n[0], shared[1]} : 2'bz;
  assign shared = !en ? {~n[0], shared[1]} : 2'bz;

  initial begin
    for (int i = 0; i < 9; i++) begin
      #1 n = 4'(i);
      #1;
      if (out[2].d[7:0] !== 8'(i) + 8'(n[1:0]) + 8'd32) $fatal(1, "tree %0d: %0d", i, out[2].d[7:0]);
      if (chain !== {4{n[0]}}) $fatal(1, "chain %0d: %b", i, chain);
      if (sums[0] !== 80'(i) + 80'd2) $fatal(1, "sums %0d: %0d", i, sums[0]);
      if (steps[0] !== i + 3) $fatal(1, "steps %0d: %0d", i, steps[0]);
      if (narrow[0] !== (n[0] ? ~n : n)) $fatal(1, "narrow %0d: %h", i, narrow[0]);
      if (wide[0] !== 80'(i) + 80'd2) $fatal(1, "wide %0d: %0d", i, wide[0]);
      if (shared !== {2{n[0]}}) $fatal(1, "shared %0d: %b", i, shared);
    end
    en = 0;
    #1;
    if (shared !== {2{~n[0]}}) $fatal(1, "shared off: %b", shared);
    if (narrow[1] !== 4'bz || narrow[2] !== ~n) $fatal(1, "narrow off: %b", narrow);
    $display("SELF_FEEDING_OK");
    $finish;
  end
endmodule
