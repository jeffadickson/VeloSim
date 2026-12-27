// Constant arrays of text and real numbers and constant records, read while a model runs and while it is built.
package pk; localparam string PS[3] = '{"red", "green", {"bl", "ue"}}; localparam real PR[0:1] = '{0.5, -2}; typedef struct {int id; string nm; real w[2];} rec_t; localparam rec_t TAB[2] = '{'{7, "seven", '{0.7, 7.5}}, '{nm: "nine", id: 9, w: '{0.9, 9.5}}};
 localparam rec_t ONE = '{1, "one", '{default: 1.25}}; endpackage
module leaf #(parameter string N = "-", parameter real R = 0, parameter int I = 0) (); initial #(I) $display("leaf %s %f %0d", N, R, I); endmodule
module mid #(parameter string N[2] = '{"a", "b"}, parameter real Q[2] = '{1.0, 2.0}, parameter int D = 100) (); leaf #(.N(N[1]), .R(Q[0]), .I(D)) u(); initial #(D+1) begin foreach (N[i]) $display("%s %f", N[i], Q[i]); end endmodule
module t; import pk::*;
  localparam string L[1:0] = '{"hi", "lo"}; localparam shortreal SR[2] = '{0.1, 3}; localparam string K[2] = '{PS[0], pk::PS[2]}; localparam string G[2][2] = '{'{"a","b"},'{"c","d"}}; int i = 1; string s, v[3]; real x; rec_t r;
  for (genvar g = 0; g < 3; g++) begin : b leaf #(.N(PS[g]), .R(PR[g % 2]), .I(g + 1)) u(); end
  if (PS[1] == "green") begin : c initial #6 $display("yes"); end else begin : d initial #6 $display("no"); end
  leaf #(.N(TAB[1].nm), .R(TAB[0].w[1]), .I(TAB[1].id)) u9(); leaf #(.N(pk::TAB[0].nm), .R(pk::ONE.w[1]), .I(10)) u10();
  mid #(.D(20)) m0(); mid #(.N('{"x", "y"}), .Q('{2.5, 3}), .D(30)) m1(); mid #(.N(K), .D(40)) m2(); mid #('{2{"z"}}, '{default: -0.5}, 50) m3(); mid #(.N(L), .Q(PR), .D(60)) m4();
  function automatic string pick(int k); return PS[k]; endfunction
  localparam int LEN = $size(PS); localparam string F = PS[1]; localparam int W = TAB[0].id + 1; logic [W-1:0] vec = '1;
  initial begin #70 $display("%s %s %s %s %s", PS[i], L[i], L[0], K[i], G[i][0]); foreach (PS[k]) $write("%s ", PS[k]); foreach (G[a,b]) $write("%s ", G[a][b]); $display("%0d %s %0d %b", LEN, F, W, vec);
    x = PR[i]; $display("%f %f %f %s", x, PR[0] + PR[1], SR[i], pick(2)); s = PS[0]; v = PS; $display("%s %s %0d %0d", s, v[2], v == PS, PS[i].len()); r = TAB[i]; $display("%0d %s %f %s %f", r.id, r.nm, r.w[1], TAB[0].nm, TAB[i].w[0]); r = ONE; $display("%s %f %s", r.nm, r.w[0], ONE.nm);
    case (s) PS[0]: $display("zero"); PS[1]: $display("one"); endcase $display("%s", {PS[0], "-", PS[1]}); $finish; end
endmodule
