// random design, seed 88300050
typedef enum logic [0:0] {E0_0 = 1'h0, E0_1 = 1'h1} e0_t;
typedef logic signed [4:0] v0_t;
typedef logic [0:0] v1_t;
typedef struct packed {logic f0; logic [1:0][3:0] f1;} s0_t;
typedef struct packed {logic [2:0] f0; v1_t f1;} s1_t;
typedef struct packed {logic [9:0] hi; logic [5:0] lo;} h0_t;
typedef union packed {logic [3:0][3:0] m0; h0_t m1; logic [15:0] m2;} n0_t;
typedef struct {n0_t f0; e0_t f1; logic [0:6] f2; h0_t f3;} u0_t;
module m0 #(parameter int W = 70) (input logic clk, input logic rst_n, input logic clk2,
  input s1_t in0 [4], input v0_t in1,
  output int o0, output n0_t o1, output n0_t o2 [5], output logic [31:0] oh);
  n0_t r1 = '0;
  longint r2 [5] = '{default:64'sh21a356481df72497};
  logic [2:18] r3 = 17'd65536;
  logic [8:0] r4;
  logic k10;
  logic k11 = 1'h1;
  logic k12 = 1'd1;
  logic k13;
  logic k14;
  logic dclk = 0;
  logic [1:0] dcnt = 0;
  logic signed [39:0] x15;
  logic signed [39:0] y16;
  logic [15:0] y19;
  logic [8:0] y20;
  logic [4:0] y21;
  logic [9:0] y22;
  h0_t c23;
  h0_t w25;
  n0_t c26 [16];
  logic [3:0][8:0] c27;
  logic [5:2][7:0] c31;
  function automatic logic [0:1] fn5(input logic [2:10] a0, input e0_t [0:2] a1, input logic [3:0] a2);
    logic [0:1] res = (14'h1 != (2'sh3 - 1'h0));
    res[0:0] = $countones(((8'sd255 == a1) ? ((^(res[0 +: 2] >>> 5'(14'd15960))) && ((|13'h1df7) ? a2[1:1] : a1[1])) : a0));
    return res;
  endfunction
  function automatic h0_t fn6(input e0_t [2:0] a0, input h0_t a1);
    h0_t res = ((a1.lo[3:2] ^ in1) <= (a0[0] >>> 2));
    priority case (({in1, in1} > (a1 == a1)))
      1'd1: begin
        for (int i7 = 0; i7 < 3; i7++) begin
          res.lo = (in1 - 15'h1);
          res.lo = a0[2];
          res.hi = {((in1 >> E0_1) | {in1, a0[1]}), (in1 ^ in1), 10'd565, a0[i7]};
        end
      end
      1'd0: begin
        case (((in1 >> a0[(32'(unsigned'(in1)) % 3)]) * (in1 ^ res.hi[(32'(unsigned'(in1)) % 10)])))
          5'd22, 5'd15: begin
            res.hi = (({a0, in1} ^ in1) + 130'(12'sd2048));
            res.hi = (in1 >>> in1);
            res = '{hi:a1, lo:1'h1};
          end
          5'd20: begin
            res.hi = ((({3{in1}} ~^ {in1, in1, in1, in1}) <<< 11) < (15'sh5232 != in1));
            res.lo = (!(~^({res.lo, 32'she9cd134a, a1.lo} - $onehot0(a1.hi[1 +: 8]))));
          end
          5'd4: begin
            res.hi = in1;
            res = '{hi:in1, lo:in1};
            res.hi = ($onehot((in1 ^ in1)) + {in1, 10'd512});
          end
          5'd8, 5'd2: begin
            res.hi = ((^in1) ? in1 : in1);
            res.lo = (~a0[(32'(unsigned'(6'sd45)) % 3)]);
            res.lo = '0;
          end
          5'd19: begin
            res = 8'd1;
            res.hi = (((2'h0 + in1) >>> 5) ~^ {5{(a1.lo - in1)}});
          end
          default: begin
            res = $signed(in1);
            res = in1;
            res.lo = '0;
          end
        endcase
        for (int i8 = 0; i8 < 4; i8++) begin
          res = '{hi:(a0[1] ? {in1, in1} : {10'sh1, in1}), lo:(((in1 - in1) != 0) ? (in1 != a1.hi) : $unsigned((~|in1)))};
          res.hi = (((res.lo[1:1] ? in1 : in1) * 129'(res.hi)) ~^ {in1, 1'h0});
        end
        for (int i9 = 2; i9 >= 0; i9--) begin
          res = (3'(a0) inside {[3'd4:3'd5], 3'h5, [3'd7:3'd7]});
          res.hi = {in1, in1};
        end
      end
    endcase
    res = '{hi:24'((in1 ^ a0[0])), lo:((in1 + 4'd8) ^ in1)};
    return res;
  endfunction
  function automatic void do32();
    c23 = 1'sh0;
    begin
      automatic int i24 = 0;
      while (i24 < 3) begin
        c23 = (x15 - i24);
        c23 = '{hi:k12, lo:(((i24 >>> x15[i24]) + (unsigned'(8'(i24)) inside {8'd0, [8'd30:8'd128], 8'd28})) >> (y16[3:0] ^ 7'd4))};
        c23.hi = x15;
        i24++;
      end
    end
    if (((1'd1 / (in0[3].f1 | 1'd1)) >>> 7'd127)) begin
      c23 = (k13 - k10);
      c23 = (14'h2000 ^ 32'h80000000);
      c23 = '{hi:k11, lo:1'h1};
    end else begin
      c23 = '{hi:$unsigned({5{k14}}), lo:(k14 * (~^in1))};
    end
    c23 = ((14'h28c0 != 0) ? ((|32'h0) ? 3'sh4 : 16'h8000) : ((^4'h5) ? c23 : 1'd1));
    c23.lo ^= (k11 >>> in0[r3[5:6]].f0);
  endfunction
  function automatic void do33();
    c26 = '{fn5(5'h1b, 7'h7f, 8'd128), (|8'sd128), (k14 ? r4 : 14'h3d69), (14'h253b != 11'd105), (|w25), (w25 == k12), 32'(x15[27]), {5{k14}}, 12'd2048, (x15 ^ k14), k11, 7'h5e, (r1.m1 * 15'h7fff), (1'h1 - w25.lo), fn6(c23.hi, '{hi:k13, lo:x15}), (10'h200 - r2[0])};
    c27 = $unsigned(x15[(32'(unsigned'(y16)) % 7) +: 34]);
    c26[r4[5:2]] = ((((^c23) ? 16'd9748 : 16'h0) + ((2'd0 != 0) ? r4 : in0[x15[26:25]].f1)) >= (x15 ^ (c23.lo <<< 5'(17'h1))));
    case (k11)
      1'd0, 1'd1: begin
        c26[r4[5:2]] = (^$clog2(4'(w25.hi[5:2] ** 1)));
        begin
          automatic logic [7:0] v28 = $signed((k12 * 17'd131071));
          c26 = '{$signed(((^c23) ? v28 : w25)), {E0_1, (k13 + v28), (c23 != 5'h1f)}, ({k11, v28[((32'(unsigned'(v28[6:0])) % 6)) + 2 -: 3]} >>> 0), {3{10'h13e}}, (|(v28[7:5] & k14)), (k13 ? $clog2(v28) : (1'h1 ? k14 : 16'hffff)), ((c23.lo[1:1] ~^ E0_0) - (k13 ~^ in1)), 2'h0, 17'((in1 ~^ k13)), ((13'd4096 - r1) - (v28 << 8)), y16, $onehot((24'd8388608 < 12'h1)), ((~^14'sd0) <= (r4 - 16'd65535)), ((v28[6:3] | k12) ^ (k14 > 13'h1000)), (in0[r3[16:17]] | (v28[r4[4:2]] << v28[x15[9:7]])), ((&7'd1) ? $unsigned(r1) : (r2[3] <<< x15[14:8]))};
          c27 = (32'((k12 != 16'd32768)) >>> 31);
        end
        case (unsigned'(5'($signed((5'h6 > k14)))))
          5'd8, 5'd22: begin
            c27 = (~&(((4'shf != 0) ? (31'h7fffffff + 10'sd999) : (x15[2:0] ==? 3'b?1?)) >= (((|8'h0) || k12) != (63'h7cca77022ee84534 * 13'h1c1a))));
          end
        endcase
      end
      default: begin
        foreach (c27[i29]) begin
          c27 = (fn6(i29, (i29 ^ c23.hi[i29])) & ((&(i29 + 11'sh400)) ? ((8'(i29) ==? 8'b0?11?000) | 8'(i29)) : ($unsigned(c23) ^ 32'(k12))));
          c27[r3[2:3]] = {E0_1, (in0[r3[5:6]].f1 * w25)};
          c26[y16[9:6]].m2 += 14'd16383;
        end
        for (int i30 = 0; i30 < 4; i30++) begin
          c27 = {3{(i30 + (16'(c23) inside {16'hffff, [16'd23349:16'd38387], [16'd64371:16'd64944]}))}};
          c27[x15[18:17]][8:2] = {k14, x15[i30], c23, (i30 >>> i30)};
        end
        c26[x15[34:31]] = (((31'sh0 - in0[x15[25:24]].f0) % ({5{16'd12416}} | 80'd1)) - ((r2[(32'(unsigned'(in1)) % 5)] >= 7'd60) & (k13 + 16'sd1)));
      end
    endcase
    c27[y16[6:5]][(32'(unsigned'(k12)) % 9)] = 16'hffff;
  endfunction
  function automatic void do34();
    c31 = (~^3'(12'h1));
    c31 = k10;
    c31[(y16[26:25] + 2)] = $signed(k11);
    c31[(x15[30:29] + 2)][(32'(unsigned'(in0[r3[8:9]].f0[0])) % 7) +: 2] = ((((|2'd3) ? 4'(c31) : (k13 ? 14'h0 : E0_0)) !=? 14'b1??01?00?10011) & (8'(31'(r4)) & 3'h7));
  endfunction
  task automatic do39();
    begin
      automatic logic [1:0] v35 = ((&1'd1) != (k12 ? 16'ha08d : 8'd0));
      begin
        automatic logic [1:0] v36 = ((v35 | 6'h3e) >>> k12);
        v35[k14 +: 1] = (k14 + r2[(32'(unsigned'(k10)) % 5)]);
        v35 = 32'((k12 ? k10 : k13));
        v35[0 +: 1] = (2'(v35[1:0]) inside {2'h3});
      end
      for (int i37 = 3; i37 >= 0; i37--) begin
        r1.m2 <= $unsigned(({r1, k14} ^ (-(v35 | v35[k10]))));
      end
    end
    if ((2'sh3 != 0)) begin
      r1 <= (14'h0 - k13);
      r1.m2 <= {(1'h1 == 10'd0), 9'h0, r3[3:17], 2'(k13)};
      begin
        automatic logic signed [3:0] v38 = 32'((r3[(r4[4:1]) + 3 -: 2] | k13));
        v38[r3[5:6]] = k14;
        r1.m0 <= '1;
        r1 <= $signed((k14 ~^ r4));
        r1 <= ((16'sh48a3 - v38[(32'(unsigned'(r2[0])) % 3) +: 2]) ^ (24'd16777215 ^ k10));
      end
    end else begin
      if ((|((r4[7:0] % (1'h0 | 1'd1)) <<< 5'(r2[(32'(unsigned'(1'h0)) % 5)])))) begin
        r1.m1.lo <= $countones((17'(2'd3) >> fn5(k10, 11'h7ff, 8'shd7)));
        r1.m1 <= ((^8'd255) ? k13 : 8'sd1);
      end
      r1.m0 <= ($signed(k14) < ((31'sh3899d686 != 0) ? 9'h0 : r4));
      r1.m1 <= {$onehot(k12), ((^r3) ? 14'sh3dd7 : 3'sd4)};
    end
    r1.m2 <= (12'hfff == r4);
    if ((&{(r1.m1.lo % (E0_1 | 1'd1)), {32'h5ba29477, 13'sh173e, k12}, 4'd11})) begin
      r1.m1 <= 8'd255;
      r1.m1 <= ((11'h25d != 0) ? k14 : r4);
      casez (((k13 * 7'h2d) < (8'(r2[(32'(unsigned'(r2[1])) % 5)]) ==? 8'b?10?0110)))
        1'b0, 1'b0: begin
          r1 <= $signed({r4, 1'sh1, 10'sd1023, k10});
          r1.m1.hi[(32'(unsigned'(15'd25603)) % 10)] <= (fn5('1, k10, r1) <= (14'h0 - (8'hff ^ r1)));
        end
        default: begin
          r1.m0 <= (~|k13);
        end
      endcase
    end else begin
      case ((2'(k13) ^ {1'h1, k11, k14})) inside
        3'b??0, 3'b0??: begin
          r1.m1.hi <= k13;
        end
        3'b1?1, 3'b1??: begin
          r1.m2[k10 +: 15] <= (2'({k14, k12}) inside {2'h3});
        end
      endcase
      r1 <= {2{8'h2c}};
      r1 <= k13;
    end
  endtask
  task automatic do42();
    if ((16'shb88b != k11)) begin
      if (($countones(r2[2]) != 0)) begin
        unique case (5'((k14 ? (k12 ? 4'h8 : 16'sh1) : (r3[14:17] - 12'd0))))
          5'd17, 5'd10, 5'd1: begin
            r4[7:1] <= {(1'd1 ? (1'((k12 ^ k11)) inside {[1'd0:1'd1], 1'd1, [1'd0:1'd1], 1'd1}) : 3'h1), 33'h1ffe97d83};
          end
          5'd30: begin
            r4[7:1] <= (8'(({r2[(32'(unsigned'(k12)) % 5)], 96'h1, 4'sh8} >>> 5'(12'd4085))) !=? 8'b1111?110);
            r4 <= '1;
          end
          5'd29: begin
            r4[0 +: 9] <= (E0_0 + (7'(r4[(32'(unsigned'(r1)) % 9)]) << r4[5:5]));
            r4 <= ($countones(5'shd) & (r3[3:3] ~^ k13));
          end
          5'd9, 5'd21: begin
            r4 <= $signed((k11 - r2[(32'(unsigned'(3'h1)) % 5)]));
          end
          5'd26: begin
            r4[r3[11:13] +: 2] <= ((k10 ^ 10'sh1b2) ^ $countones(4'd15));
          end
          default: begin
            r4[1:0] <= (r1.m2 == k13);
          end
        endcase
        begin
          automatic int i40 = 0;
          repeat (4) begin
            r4 <= i40;
            i40++;
          end
        end
        if ((^{k13, ((|32'h80000000) ? k11 : 1'h0), k13, r4[7:1]})) begin
          r4[0 +: 2] <= (17'sh1eddb - 1'sh0);
        end else if ((r3 != 0)) begin
          r4 <= ((2'h2 ~^ 66'h3ffffffffffffffff) + ((^r4[4:3]) ? k14 : k12));
          r4[0:0] <= ((k11 + (6'h0 ==? 6'b1?1010)) % ({8'd107, 10'h0} | 18'd1));
          r4 <= ((&9'h100) ? {2{r3}} : (4'h0 + r3));
        end
      end else begin
        r4[7:0] <= (((r4[0:0] & k12) ~^ (&130'sh3ffffffffffffffffffffffffffffffff)) ? 3'((((&r2[(32'(unsigned'(k13)) % 5)]) && (|14'shc39)) * {9'd132, 8'h1, r3, r3[15:16]})) : fn5((E0_0 - k13), (k10 >>> 5'(r4)), ((&8'h15) ? k13 : 12'sh349)));
      end
      for (int i41 = 0; i41 < 9; i41++) begin
        r4[1 +: 8] <= ((unsigned'(8'(i41)) inside {[8'd154:8'd169], 8'h1}) | (r1.m0 > k10));
        unique case (2'(((r2[1] < k14) - {k11, r3[6:6], 24'd16777215, r4})))
          2'd0: begin
            r4[5:4] <= i41;
          end
          2'd2, 2'd3: begin
            r4[(32'(unsigned'(i41)) % 9)] <= ((i41 | i41) != (k11 - i41));
          end
        endcase
        if ((i41 != k12)) continue;
      end
    end
  endtask
  logic [2:10] kv44 = 9'd412;
  e0_t [0:2] kv45 = 3'h1;
  logic [3:0] kv46 = 4'd15;
  localparam logic [0:1] K43 = fn5(9'd412, 3'h1, 4'd15);
  initial #1 if (K43 !== fn5(kv44, kv45, kv46)) $display("CONST %m.K43");
  always_comb begin
    x15[20:16] = (k10 - 15'h71dc);
    x15[30:21] = (11'sh6b9 >>> k14);
  end
  assign oh = 32'(r1) ^ 32'(r3) ^ 32'(r4) ^ 32'(k10) ^ 32'(k11) ^ 32'(k12) ^ 32'(k13) ^ 32'(^k14) ^ 32'(^x15) ^ 32'(y16) ^ 32'(^c23) ^ 32'(^w25) ^ 32'(c27) ^ 32'(c31);
  assign o2 = '{({r4[7:6], y16[0:0]} !=? 3'b010), ($signed(k10) ==? 1'b1), ($unsigned(k10) <<< 2), (((10'h3ff != 0) ? 1'sd1 : 3'd7) <= 4'h4), (2'(9'd438) * $unsigned(9'h1))};
  assign y16 = x15;
  assign y22 = x15[30:21];
  assign x15[39:31] = (in0[2] <= y19);
  assign x15[15:0] = (6'h30 > 24'sh3b14f8);
  always_ff @(posedge dclk) begin
    do42();
  end
  always @(posedge dclk) begin
    if (k13) begin
      if ((^{E0_1, ((^r2[0]) && (^130'h3ffffffffffffffffffffffffffffffff)), 9'd101, k10})) begin
        r2[(32'(unsigned'(k10)) % 5)] <= {($onehot0((15'h7fff == 8'sh0)) >>> (k12 ? k13 : k10)), ({r4[8], 9'h2} - (3'h6 ^ r2[2]))};
      end
      r2[(32'(unsigned'(16'sh1)) % 5)] <= $signed((~|$countones(k14)));
    end
  end
  assign w25 = '{hi:k13, lo:c23};
  initial begin
    #454;
    k14 = '0;
  end
  always @(posedge dclk) begin
    do39();
  end
  always_ff @(posedge clk) k11 <= k11;
  initial begin
    #394;
    k13 = 1'h1;
  end
  always_comb begin
    do34();
  end
  initial begin
    #14;
    k14 = 1'h1;
    k14 = k14 + 1'd0;
  end
  always_comb begin
    do32();
  end
  always_comb begin
    do33();
  end
  always_ff @(posedge clk) begin
    dcnt <= dcnt + 1;
    dclk <= dcnt[1];
  end
  assign o0 = {2'((c31[(y16[27:26] + 2)][3:3] ? k13 : y16)), {c27[3], c23.hi}};
  assign o1 = (($signed(1'h1) != {4'h9, k12}) << 1);
  initial begin
    #354;
    k13 = 1'd0;
    k13 = 1'd1;
    k13 = 1'd1;
  end
  always @(negedge clk) begin
    if ((^(k14 - 11'h7ff))) begin
      if ((|2'((in1 <= 2'h3)))) begin
        r3[9] <= $unsigned($signed((31'h66e8363f - c31)));
      end
      r3[5:6] <= ((12'h5df ^ y16) ~^ (3'h0 * y16));
      r3 <= {16'sd0, 13'h1, (c27[y16[26:25]] / ({1'h1, 4'h0, c31[3][6 +: 2]} | 7'd1))};
    end
  end
  always_ff @(posedge clk or negedge rst_n) if (!rst_n) k12 <= 1'd1; else k12 <= 1'd1;
  assign y21 = x15[20:16];
  always_ff @(posedge clk) k10 <= k10;
  assign y19 = y16[15:0];
  assign y20 = y16[39:31];
endmodule
module dut #(parameter int W = 70) (input logic clk, input logic rst_n, input logic clk2,
  input logic [16:0] in0 [5], input s1_t in1,
  output logic [31:0] o0, output n0_t o1, output logic [8:2] o2, output logic [31:0] o3, output logic [31:0] oh);
  e0_t [4:0] r47 [4] = '{default:5'h0};
  logic [3:0][1:0] r48 = 8'd93;
  e0_t k56;
  logic [15:0] z49 = '0;
  v1_t [0:3] z50 = 4'd0;
  s1_t c57;
  e0_t c58;
  logic [23:0] c59;
  e0_t w60;
  logic nclk = 1;
  logic [2:0] q62;
  n0_t q63;
  n0_t q64 [5];
  logic [10:0] q65;
  s1_t q67 [8:5];
  int q68;
  n0_t q69;
  n0_t q70 [5];
  logic [41:0] q71;
  logic [31:0] c72;
  v1_t c73;
  v0_t c78 [3:0];
  n0_t c80;
  n0_t c81;
  task automatic tk51(input s1_t a0, output logic signed [15:0] z);
    z = $unsigned(a0);
    begin
      automatic logic [1:0] v52 = $unsigned((14'h1 * 4'd8));
      v52[1:0] = (((v52 - 1'd1) + ((^16'hffff) ? 11'd2047 : 9'd256)) & ({24'h1, z[0], 10'h0, a0} + $countones(13'h1000)));
      z[13] = '1;
      z[12 +: 4] = $onehot((((10'sd1 > 5'h17) > (5'hc - 15'd0)) ^ {(6'sh18 == 32'h80000000), (14'h27c7 % (2'h3 | 2'd1)), ((^10'h1) ? 14'h1 : 2'sh2), 4'h7}));
      casez (4'(((11'd1 ^ a0.f0[(32'(unsigned'(13'h1)) % 3)]) % (((^7'h7f) ? 31'h40000000 : 3'h0) | 31'd1))))
        4'b0?10, 4'b1100: begin
          z[3] = ((4'sh1 | 7'd127) >= 7'd127);
          z[12] = '1;
        end
        4'b1???, 4'b?011: begin
          z = (3'h0 !=? 3'b?10);
          z = (1'd1 + $unsigned($signed(((&12'sh1) ? 15'sh1 : 13'sh1))));
        end
        default: begin
          z[8:5] = (2'd1 << 2'd0);
          z = '0;
          z[7:3] ^= {(v52[((32'(unsigned'(v52)) % 2)) + 0 -: 1] >>> 1), 2'h3, 10'h3b5, (^a0)};
        end
      endcase
    end
    if ((|({16'h1, 130'h0, 4'hf} + 11'h400))) begin
      casez (5'(((11'h229 + 15'h4607) | {a0, 1'd1, 14'd8192})))
        5'b10110, 5'b???0?: begin
          z = (6'ha + 11'sh0);
        end
        5'b101??, 5'b0110?: begin
          z -= ((|8'sh1) ? 9'h1 : 7'h2);
          z[8:8] = $onehot0(z[7:1]);
          z = 4'h1;
        end
        5'b?111?, 5'b0??11: begin
          z = (((&7'sd14) ? 16'hffff : 12'sd0) <= (3'h4 >>> a0.f1));
        end
        5'b11???, 5'b11101: begin
          z[(32'(unsigned'(100'h0)) % 16)] = (3'h3 + z[14:5]);
        end
        default: begin
          z[(32'(unsigned'(a0.f0)) % 16)] = {1'(5'h1c), ((1'sd1 ? (z[(32'(unsigned'(z)) % 16)] < 7'd21) : 9'h1ff) - (2'h2 < {z, 13'sh1f2b, 1'sd1, 15'h4bdb})), ((2'h0 & 1'd0) >> 0), 12'd0};
        end
      endcase
    end else if ((^z[14:2])) begin
      if ((^((14'sh274f % (3'h6 | 3'd1)) ~^ {32'h2ee2c1ac, 12'd1180, 5'd1}))) begin
        z &= $onehot((7'h79 + a0.f0[1:0]));
        z[(32'(unsigned'(5'd26)) % 16)] = ({16'sh0, 4'she, 32'sh958767eb, 7'sd92} + $signed(2'sd0));
      end
    end
  endtask
  task automatic tk53(input logic [4:2][7:0] a0, input v0_t a1, input v1_t [2:0] a2, output s1_t z);
    z = 7'h78;
    if ($onehot0((~|10'sd1023))) begin
      if ((((^16'd39976) ? (a0 + 9'h100) : (12'd2443 + 14'h177c)) != 0)) begin
        z.f1 = ((13'h1fff + a2[(32'(unsigned'(11'sh0)) % 3)]) ~^ ((&10'h136) ? 128'h0 : z));
        z.f0 = (1'((11'h0 < a0[4])) inside {1'h1, 1'b?});
        z.f0 = (((&9'd511) ? ((&32'h1) ? z.f0[2:2] : z.f0) : (z >>> z)) ~^ (~&a1));
      end
      if ((|((1'h0 !=? 1'b?) ^ {5{13'd4096}}))) begin
        z.f1 = ((((15'd4656 <= 8'd255) + {13'sh1fff, 5'h2, a2}) ^ {4{(a1 | 3'h7)}}) >= z.f1);
      end
    end
  endtask
  function automatic logic [8:0] fn54(input n0_t a0, input v1_t [4:0] a1);
    logic [8:0] res = (in1.f0[0:0] ? (in1.f0[2:1] >> 5'(11'h443)) : {a1, in1.f1, 12'h8c4});
    res[(32'(unsigned'(in1.f0)) % 2) +: 8] = (((in1 & a1[3]) % ((a1[(32'(unsigned'(10'h3ff)) % 5)] ? in1 : in1.f0) | 4'd1)) < ((a1[(32'(unsigned'(16'd11280)) % 5)] < a0.m1.lo) >>> in1));
    return res;
  endfunction
  function automatic s1_t [2:0] fn55(input s0_t a0, input s1_t [3:0] a1);
    s1_t [2:0] res = 1'sh1;
    res = ($unsigned($countones(a1[(32'(unsigned'(14'd1660)) % 4)])) ^ ((^res) ? a1[(32'(unsigned'({a0.f1, a1, a1[0]})) % 4)] : ((a0 * a1) + (1'd1 * 2'h2))));
    if ((^5'((16'd65535 + a0.f1[(32'(unsigned'(15'h3c9d)) % 2)])))) begin
      res = {$countones((9'sh108 / (1'h1 | 1'd1))), (7'd34 >> 1'h1), (-{a1[(32'(unsigned'(3'd1)) % 4)].f0[(32'(unsigned'(3'd1)) % 3)], 9'h1ff, 10'h3fb, 11'sh400})};
    end
    return res;
  endfunction
  function automatic void do83();
    c78 = '{default:u61.k10};
    for (int i79 = 3; i79 >= 0; i79--) begin
      c78 = '{((9'({<<2{c72[27:19]}}) | 1'd0) - {3{r48}}), $signed(dut.u66.fn5(c59, i79, i79)), (~^((|q70[(32'(unsigned'(i79)) % 5)]) ? 12'h1 : c73)), (in1.f0[2:2] ~^ (q71 - dut.u66.r1.m1.hi))};
    end
  endfunction
  task automatic do84();
    casez (dut.u66.k12)
      1'b0: begin
        r47[q71[2:1]] <= ((4'd9 - c78[c72[19:18]]) ==? 5'b0?110);
      end
      default: begin
        r47 <= r47;
        r47[c72[26:25]] <= 16'((1'h1 - r48));
        r47[3][(32'(unsigned'(c81)) % 5)] <= E0_1;
      end
    endcase
    if ((&((w60 ^ q64[(32'(unsigned'(dut.u66.k12)) % 5)]) | (6'd63 >>> dut.u66.r1.m2[14])))) begin
      r47[q62[2:1]] <= (|z50[q71[8:7]]);
      r47 <= '{{5{$signed(r48[q71[20:19]][0:0])}}, fn54(15'h7769, '0), 2'h1, 16'((q69 + 13'd8191))};
    end
    r47[c72[12:11]] <= ((8'sh41 != 0) ? c80.m1.hi : r48[q65[10:9]]);
    case (4'(24'((17'(in0[(32'(unsigned'(7'd3)) % 5)]) inside {17'h4772, [17'd12158:17'd128080]}))))
      4'd14: begin
        r47[2] <= (fn55('{f0:c78[c59[1:0]], f1:c80.m0}, dut.u66.r1) + (c80 * 11'd241));
        r47 <= r47;
      end
      4'd12: begin
        r47[c72[23:22]][(32'(unsigned'(13'sh1fff)) % 5)] <= e0_t'(1'({((&14'd1) ? (q70[3].m0[1] ^ q70[(32'(unsigned'(q65)) % 5)].m1) : {4'hf, q63.m2, c73}), (((E0_0 + 9'h0) | $unsigned(c72)) ^ {1'sd1, c73}), ((c78[c59[18:17]] != 0) ? ((&11'h337) ? dut.u66.r1.m0 : q69) : (c57 & 10'h37))}));
        r47[q71[23:22]][(32'(unsigned'(c80)) % 5)] <= c58;
      end
      4'd3: begin
        r47[0] <= 130'sh1;
        r47[0] <= dut.u66.k12;
        r47[c59[18:17]] <= (q70[(32'(unsigned'(z50)) % 5)].m2[14] ? (c59[6:2] ~^ z49) : (u61.k10 ? 11'she0 : 14'd8166));
      end
      4'd15: begin
        r47[z49[3:2]][(32'(unsigned'(7'd127)) % 5)] <= E0_0;
      end
      default: begin
        r47 <= '{u61.k10, q68, 7'h40, c78[c72[2:1]]};
      end
    endcase
  endtask
  s0_t kv95 = '{f0:'0, f1:8'hff};
  s1_t [3:0] kv96 = 16'd1;
  localparam s1_t [2:0] K94 = fn55('{f0:'0, f1:8'hff}, 16'd1);
  initial #1 if (K94 !== fn55(kv95, kv96)) $display("CONST %m.K94");
  assign o0 = '1;
  assign q65[10:8] = (c57 & z50);
  assign w60 = e0_t'(1'(c58));
  initial begin
    #324;
    u66.k14 <= 1'd1;
    u66.k14 <= 1'd0;
  end
  always_comb k56 = E0_0;
  assign o3 = 1'h1;
  assign o1 = 4'h8;
  assign q71[41:34] = {12'h0, 8'd128};
  initial begin
    #64;
    u61.k13 = u61.k13 + 1'h0;
    #160;
    u61.k13 = u61.k13 - 1'd0;
    u61.k13 = u61.k13 - 1'd0;
    u61.k13 = u61.k13 - 1'd0;
    #180;
    u61.k13 = u61.k13 ^ 1'h0;
  end
  assign q71[1:0] = ((^9'sh0) ? q65[1:0] : 1'(u61.k10 ** 4));
  initial begin : pr93
    static v1_t [0:3] v91 = '0, v92 = 4'd11;
    while (1) begin
      @(posedge clk);
      fork
        begin #4; v91 = (11'((c73 + 11'h4d1)) inside {11'd1024, 11'b????0?1?11?, 11'd1}); end
        begin @(negedge clk); v92 = ((|q69) ? (E0_0 && c72[q71[28:24]]) : 31'(10'h0)); end
      join_none
      wait fork;
      z50 <= ((12'sd2048 + c80) ^ (v91[q71[8:7]] ^ v91));
    end
  end
  initial begin : pr90
    static logic [15:0] v86 = 16'd32476, v87 = 16'h1;
    forever begin
      ev89.get(v86);
      @(negedge clk) z49 <= v86;
    end
  end
  initial begin : pr88
    static logic [15:0] v86 = 16'd32476, v87 = 16'h1;
    forever begin
      @(posedge clk);
      #4;
      v86 = {4{(9'h1a9 - 5'h1)}};
      ev89.put(v86);
    end
  end
  always_ff @(posedge clk) begin
    do84();
  end
  always_comb begin
    do83();
  end
  always_comb begin
    c57 = k56;
    c58 = e0_t'(1'(r47[1][(32'(unsigned'(15'h7758)) % 5)]));
    c59 = (11'h400 - 8'd255);
    c57 = z50[c59[21:20]];
  end
  m0 u61 (
    .oh(q65[7:6]),
    .rst_n(rst_n),
    .o1(q63),
    .o2(q64),
    .clk2(clk2),
    .clk(1'b0),
    .in1($signed(c58)),
    .in0('{default:'0}),
    .o0(q62));
  always_comb begin
    c80 = (dut.u66.r1 != (3'd2 * 16'sh0));
    c81 = E0_1;
    if ($unsigned((r47[0][(32'(unsigned'(9'shbe)) % 5)] % (u61.k14 | 1'd1)))) begin
      if ((^(((^7'd0) ? q69 : c72[18:8]) ~^ (6'd32 ^ 32'h0)))) begin
        if ((|3'h7)) begin
          c81.m2[2] = $signed(100'shfffffffffffffffffffffffff);
          c81.m0 = c78[c72[17:16]];
        end else begin
          c81 = $signed(((c73 ~^ 7'd105) < (~|q70[(32'(unsigned'(q68)) % 5)].m2)));
          c80.m0[q71[3:2]] = (c73 - q70[3].m0);
        end
        c81 = {10'sh0, 7'h40, c81.m1.lo[3], in1.f1};
      end else if ((&({12'hb57, 1'sd0, 12'h1} | (3'h4 ~^ 8'h1)))) begin
        c80 = c78[3];
        if ((&($signed(w60) ^ 200'(q63.m0)))) begin
          c80 = ((c73 ? (3'sd0 ^ 12'sh0) : $onehot(r48[c59[1:0]])) == ((q70[1].m1.hi[9:0] <= u61.k14) ^ (c73 >>> c73)));
          c81.m1 = c73;
          c81 = {2{r47[z49[5:4]][1]}};
        end else begin
          c80.m0[z49[3:2]][1:1] = $unsigned((130'((|c80.m1.lo)) >>> 12));
        end
      end else begin
        begin
          automatic logic signed [15:0] v82 = 16'sh4cd8;
          tk51('{f0:(r48[z49[11:10]][1 +: 1] ^ c80), f1:(c81.m1 - u61.k14)}, v82);
          c80 = (32'((c72[23] - c80)) + v82);
        end
        c81.m1 = (((|(q62 | q63)) ? ((dut.u66.r1.m1 ~^ c58) >>> r48[3][0:0]) : ((q70[(32'(unsigned'(q63)) % 5)].m2 + 13'sd6464) | (2'h2 << 1))) + ({dut.u66.r1, (8'shff * k56)} ^ {(c80.m0 * c72[11:7]), 2'h1, $signed(c78[2]), dut.u66.r1}));
      end
    end else if (((&q70[(32'(unsigned'(c78[q71[19:18]])) % 5)]) + (dut.u66.k12 >>> 0))) begin
      c81.m1 = (c72 ^ {((11'h69 + 1'h1) == (z50 * 14'd6852)), (dut.u66.r1 * q68)});
    end
    c80.m1.lo = {c80.m0, c81, c78[z49[12:11]]};
    c81 = (-((16'h1 > (&q69)) == {(10'h1 >>> 5'(31'h55ebb8f0)), q63, fn54(3'h7, 2'sd1)}));
  end
  assign q67 = '{{12'd1, w60, 15'sh7fff, c58}, $onehot(6'h0), $signed(16'hdc12), (31'h7fffffff ~^ in0[(32'(unsigned'(q62[(32'(unsigned'(4'h8)) % 3)])) % 5)])};
  mailbox #(logic [15:0]) ev89 = new;
  always_ff @(posedge clk) begin
    r48[c59[6:5]] <= ({4{11'h400}} << c72);
    begin
      automatic logic signed [15:0] v85 = 16'sd5359;
      tk51('{f0:(c80 <= 9'h104), f1:(3'h4 ^ in1.f1)}, v85);
      v85[c72[23:20]] = (({{in0[(32'(unsigned'(1'd1)) % 5)], q68, dut.u66.r1.m0, z49}, (6'h2d * c59[(32'(unsigned'(v85)) % 24)]), (11'h7ff | c72)} < {c78[c72[9:8]], v85[9:7], v85, $unsigned(r47[q71[14:13]])}) ^ {(8'hff + v85[c59[18:15]]), v85[2 +: 6], (q70[(32'(unsigned'(10'sh1d0)) % 5)] ~^ r47[0][(32'(unsigned'(7'h39)) % 5)])});
      r48 <= {4{c80}};
      r48[c72[2:1]] <= '1;
    end
  end
  initial begin
    #4;
    u61.k13 = 1'h0;
  end
  assign o2 = (((16'sh3301 ^ c72) <<< 29) - 17'(((&q64[(32'(unsigned'(c73)) % 5)]) ? dut.u66.r1.m2 : q63.m2[2 +: 11])));
  assign q65[5:0] = (k56 * {5{z49[1:1]}});
  assign oh = 32'(r48) ^ 32'(^k56) ^ 32'(z49) ^ 32'(^z50) ^ 32'(c57) ^ 32'(c58) ^ 32'(c59) ^ 32'(w60) ^ 32'(q62) ^ 32'(q63) ^ 32'(q65) ^ 32'(u61.k14) ^ 32'(^u61.k10) ^ 32'(q68) ^ 32'(q69) ^ 32'(q71) ^ 32'(dut.u66.k14) ^ 32'(dut.u66.k12) ^ 32'(dut.u66.r1) ^ 32'(c72) ^ 32'(^c73) ^ 32'(c80) ^ 32'(^c81);
  always @(clk) nclk = ~clk;
  m0 u66 (
    .rst_n(rst_n),
    .clk(clk),
    .o2(q70),
    .clk2(clk2),
    .o1(q69),
    .oh(q71[33:2]),
    .in1(((32'h80000000 >>> 7'h0) <= u61.k14)),
    .in0(q67),
    .o0(q68));
  always_comb begin
    c72 = (11'h2f3 + q71);
    c73 = ((12'ha50 & u61.k14) + (c59[22:11] ^ dut.u66.r1));
    casez ({4{(q68 == 14'd16383)}})
      4'b0011, 4'b001?: begin
        c72 = 127'({dut.u66.k12, 32'd788288191});
        {c73, c72} = ((E0_0 + (dut.u66.r1.m0[z49[5:4]][0:0] ? u61.k10 : 6'd63)) >>> dut.u66.k14);
        priority case (2'(({in1, 16'h767} + (4'sh8 >= q63.m1.hi))))
          2'd1, 2'd2: begin
            c72[3:0] = ((((12'sh800 <<< 8) ^ (13'h1a96 | r48[q71[24:23]])) ^ ($signed(q62[0:0]) * (z50[q65[7:6]] ? 15'd0 : 6'h1))) + (((w60 - 6'sh3f) * (5'd0 >> 0)) <<< 6));
          end
          2'd0: begin
            c73 = r47[3][(32'(unsigned'(dut.u66.k12)) % 5)];
          end
          default: begin
            c72[12] = (2'd1 > dut.u66.k14);
          end
        endcase
      end
      4'b1011, 4'b0?0?: begin
        begin
          automatic n0_t v74 = ($countones(q63.m1) == {7'h0, q70[(32'(unsigned'(3'd1)) % 5)], q69});
          v74.m2[5 +: 7] = '0;
          c72[z49[6:2]] = (c58 ? {q70[0].m0[0][q65[9:8]], dut.u66.k12} : (q69 + v74.m2[10 +: 6]));
          c72 = (c59[(32'(unsigned'(q65[6:5])) % 24)] ^ 13'h1000);
          c73 = {(6'sd43 != k56), (16'(q70[(32'(unsigned'(v74)) % 5)]) inside {16'b???0??0?10?10??0, 16'd31813, [16'd62222:16'd65223], 16'd1})};
        end
        unique case (2'(((7'd64 <<< 5'(9'h1cd)) + $signed(q70[(32'(unsigned'(2'd1)) % 5)]))))
          2'd1, 2'd2, 2'd3: begin
            c73 = (fn55(1'd1, (15'sh7fff + q68)) + {(r48[1][(0) + 0 -: 1] - c57.f0[2:1]), (dut.u66.r1 + 24'h1b2559), ((unsigned'(24'sh1) inside {24'b??????1?1?0?0??10????011}) >> dut.u66.k12), ((q70[(32'(unsigned'(14'h1)) % 5)].m1 ~^ q71) + (-3'sh6))});
            c73 = (!q70[(32'(unsigned'(12'd422)) % 5)]);
            c73 = (fn54(dut.u66.r1, r47[z49[14:13]]) > (r48[q65[2:1]][q62[2:2]] ? $signed(12'sh800) : (w60 - 8'h54)));
          end
          2'd0: begin
            c72 = (({72'hb71297113dee247a90, (dut.u66.r1 >>> 5'(14'h390b)), (r48 - 7'sh0)} <<< 11) - 8'(40'((E0_1 ? dut.u66.k12 : 12'h1))));
          end
        endcase
        begin
          automatic logic [11:0] v75 = ((&(3'd7 | 16'd65241)) && (|(dut.u66.k14 - dut.u66.r1.m2)));
          v75[5:0] = 1'(8'(v75[9:3]));
          c73 = (u61.k14 + ((&(dut.u66.k14 * dut.u66.r1.m2[15:14])) ? ((q71 <<< 20) << r47[z49[3:2]][1]) : (4'(w60) == (v75 + 9'h79))));
        end
      end
      default: begin
        c73 = (2'(q70[(32'(unsigned'(dut.u66.k12)) % 5)].m0[2][2:1]) - {q64[(32'(unsigned'(15'h0)) % 5)].m0, c57.f0});
      end
    endcase
    unique case (((1'(dut.u66.k12) inside {[1'd0:1'd1]}) - (15'h0 == 5'hf)))
      1'd0, 1'd1: begin
        begin
          automatic logic signed [15:0] v76 = 16'sh1;
          tk51('1, v76);
          c72 = (c58 <= v76);
          c73 = {((v76[z49[5:2]] - q62[2:1]) - {4{v76}}), (q62 * dut.u66.k12), (c57.f0[0:0] / (dut.u66.k12 | 1'd1)), (~&(dut.u66.r1 - v76[11]))};
          c72[16:1] = ((&q71) ? (dut.u66.k12 / (v76[7:2] | 6'd1)) : v76[3 +: 9]);
        end
        for (int i77 = 0; i77 < 3; i77++) begin
          c72[i77 +: 19] = fn54({q70[(32'(unsigned'(c57)) % 5)], q70[(32'(unsigned'(c59)) % 5)].m2, k56}, (in1.f1 | i77));
        end
        c72 = ((12'h0 > 5'h1f) <= (8'hfc ==? 8'b011?01?0));
      end
      default: begin
        c72 = (k56 ? (q62[0:0] - 4'shd) : (z49 ^ q70[(32'(unsigned'(dut.u66.k14)) % 5)].m1.lo[4:1]));
      end
    endcase
  end
endmodule
module t;
  logic clk = 0, rst_n = 1, clk2 = 0;
  int cyc = 0;
  localparam int W = 70;
  logic [63:0] s0 = 64'h7125cb4f2df47849, s1 = 64'h9da33c6f7ac5097;
  function automatic logic [63:0] nx(input logic [63:0] v);
    v ^= v << 13; v ^= v >> 7; v ^= v << 17; return v;
  endfunction
  logic [16:0] in0 [5] = '{default:17'h1f110};
  s1_t in1 = '{f0:'0, f1:1'd0};
  logic [31:0] o0;
  n0_t o1;
  logic [8:2] o2;
  logic [31:0] o3;
  logic [31:0] oh;
  dut dut(.clk(clk), .rst_n(rst_n), .clk2(clk2), .in0(in0), .in1(in1), .o0(o0), .o1(o1), .o2(o2), .o3(o3), .oh(oh));
  always @(posedge clk) begin
    s0 <= nx(s0); s1 <= nx(s1 + 64'd1); cyc <= cyc + 1;
    if (s1[10 +: 2] == 0) in1 <= 4'(s0 >> 10);
  end
  initial begin
    for (int k = 0; k < 60; k++) begin
      #5 clk = 1; #2 rst_n = (k % 23) != 3;
      #1 $display("%0d %h %h %h %h %h", cyc, {o0}, {o1}, {o2}, {o3}, {oh}); #2 clk = 0;
      #3 $display("%0d %h %h %h %h %h", cyc, {o0}, {o1}, {o2}, {o3}, {oh});
    end
    $finish;
  end
endmodule
