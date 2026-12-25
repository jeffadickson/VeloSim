// random design, seed 88300040
package pk;
  typedef struct packed {logic [1:0] f0; logic [199:0] f1; logic [2:0] f2;} s0_t;
  typedef struct packed {logic signed [0:0] hi; logic [14:0] lo;} h0_t;
  typedef union packed {logic [15:0] m0; h0_t m1; logic [7:0][1:0] m2; logic [3:0][3:0] m3;} n0_t;
  typedef struct {logic [4:0][15:0] f0; logic [16:0] f1; n0_t f2; logic [7:0] f3;} u0_t;
  localparam logic [0:0] K0 = 1'h1;
  localparam logic [16:0] K1 = 17'h1;
  localparam logic [2:0] K2 = 3'h4;
  function automatic s0_t [1:0] fn1(input logic [128:0] a0);
    s0_t [1:0] res = $signed(14'hd4c);
    for (int i2 = 0; i2 < 4; i2++) begin
      for (int i3 = 0; i3 < 3; i3++) begin
        res[0].f1 = {2{(9'shfc >= (|1'h1))}};
        res[(32'(unsigned'(7'd24)) % 2)] = '{f0:16'd1, f1:3'h6, f2:8'd19};
      end
      priority case (({6'h33, a0[i2], 14'h2000} == $unsigned(6'd32)))
        1'd0: begin
          res[(32'(unsigned'(1'h0)) % 2)] = '{f0:{5{(|(res ^ 13'sd2297))}}, f1:{(-2'd2), ((~|8'h60) < (~res[(32'(unsigned'(9'd256)) % 2)])), 100'(5'sh1), (~(4'd1 ^ 15'd16384))}, f2:i2};
          res = '1;
          res[(32'(unsigned'(i2)) % 2)].f0[1:1] = ((160'((11'd1024 ^ i2)) - {res[(32'(unsigned'(7'd127)) % 2)].f0}) & (5'(5'he) inside {5'h0, 5'b?00??, 5'd14}));
        end
        1'd1: begin
          res[1].f1 = (8'(8'((res[(32'(unsigned'(15'sd13334)) % 2)] - 1'h1))) inside {8'd1, 8'h0, [8'd69:8'd136], [8'd7:8'd241]});
          res[(32'(unsigned'(4'hb)) % 2)] = '{f0:((^7'h7f) << 0), f1:14'd1, f2:(~|(~&9'd256))};
        end
      endcase
      if ((~&{9'sh63, 16'sd65535})) begin
        res = ((3'(((a0 != 0) ? (~^10'h0) : 3'sh7)) inside {[3'd4:3'd4], 3'h1, [3'd4:3'd6]}) >>> 5'(((9'shd6 | a0) | (i2 | 13'ha14))));
        res[(32'(unsigned'(16'h8000)) % 2)] = {4{(8'h0 >> 8)}};
      end else begin
        res[(32'(unsigned'(a0)) % 2)] = '{f0:(5'h1 - 9'h1a2), f1:32'd4294967295, f2:16'd28544};
      end
    end
    return res;
  endfunction
  function automatic logic [3:0][1:0] fn4(input h0_t a0, input h0_t a1);
    logic [3:0][1:0] res = '0;
    res = ((res[(32'(unsigned'(res[3][0 +: 2])) % 4)][0 +: 2] == res[1][(32'(unsigned'(a1)) % 2)]) < (40'h1 ^ 8'h44));
    res = 8'h0;
    begin
      automatic logic [7:0] v5 = ((1'h1 ? 1'd1 : a1.hi) | {15'h7fff, 16'h781b, res[(32'(unsigned'(24'd8388608)) % 4)]});
      res[3] += 200'(8'h80);
    end
    return res;
  endfunction
  function automatic int tk6(input n0_t a0, inout s0_t [2:0] z);
    z = ((2'd1 + a0.m0[3:2]) == (1'h1 | 66'h20000000000000000));
    case (3'(z[(32'(unsigned'((11'd1719 > 9'h24))) % 3)]))
      3'd1, 3'd7: begin
        if ((|(1'h0 - z))) begin
          z = ((&({2{3'h4}} ~^ 4'h5)) & (14'd1 <<< 5'({16'd32768, a0, 31'h40000000, a0})));
        end else if ((((5'd13 & 14'h3fff) + {11'd0, 3'sh4, z[(32'(unsigned'(9'sh1)) % 3)].f0, 8'sd179}) != 0)) begin
          z[(32'(unsigned'(5'h16)) % 3)] = {3{3'd4}};
          z[2].f2[2:1] = '0;
          z[(32'(unsigned'(a0.m1.lo[2:1])) % 3)] = ((9'h100 << 5'h1d) + {2{(11'sd1 - 32'd1)}});
        end else begin
          z[1].f2 = z;
        end
        z[(32'(unsigned'(z[(32'(unsigned'(128'h7140ceb3b45e3843d7b1cf52891b8178)) % 3)])) % 3)] = (z - z[(32'(unsigned'(a0.m0)) % 3)]);
        z[(32'(unsigned'(6'sh0)) % 3)].f1 = ((-3'd7) - {5{13'h210}});
      end
      default: begin
        z[(32'(unsigned'(15'd0)) % 3)] = '{f0:(5'h1 + 5'd1), f1:(15'h1 * 1'h1), f2:(5'h0 <= 8'h25)};
        priority case ({5{z[0].f0[0 +: 1]}})
          5'd24: begin
            z[(32'(unsigned'(32'sh80000000)) % 3)] = '{f0:{3{6'd63}}, f1:((10'h0 * 14'h1531) + (~|1'd1)), f2:((a0.m3 != 0) ? (a0 >>> 1) : ((a0 != 0) ? z[(32'(unsigned'(z)) % 3)].f2 : 9'h26))};
            z = (((a0 >= 9'h96) >= (8'h1 + 4'shf)) ? (((a0 ^ a0.m2) + {6'd63, 4'd0}) + 1'h1) : (z + ((9'd99 * a0) ~^ 200'(14'h0))));
          end
          5'd8, 5'd0: begin
            z[(32'(unsigned'(9'h15b)) % 3)].f0 = a0.m2;
          end
          5'd11: begin
            z = (((&z) ? 8'd195 : a0) < 24'(7'h17));
            z[2].f0 = {$clog2((16'd63493 + 9'd1)), a0};
          end
          5'd4, 5'd21: begin
            z[1] = ((|16'h0) ? a0 : 16'hb0b4);
            z[0] = (((12'sd2048 >> a0.m1.lo) != $unsigned(9'h1)) ? (((a0.m0 & 2'd0) & {12'hc5e, 24'hffffff}) * (5'd24 - {16'd65535})) : (8'({(24'd14223754 & 31'h40000000), 1'd1, 129'he08290c6db94709d2ad07dfc2b45e677, (z <= 6'd0)}) ==? 8'b100??101));
            z[1] = {2{(9'sd256 | 8'shff)}};
          end
          default: begin
            z[1].f2 = (((~&a0) >= 2'h3) ? (12'hcf4 ^ (9'h1ff >> 2)) : ((((^4'd8) ? 1'd0 : 16'h84b4) >> 5'(14'h3fff)) + ((z[2].f2 ^ 5'd1) << 5'(31'h40000000))));
          end
        endcase
      end
    endcase
    z = (16'sd0 <= ((^9'h13d) ? (10'd1023 + 10'h1) : (a0 ~^ 16'd1)));
    if ((|(((^14'd8192) ? 5'h1 : 9'h57) ^ ((&17'h0) ? 5'h1c : 5'sd1)))) begin
      casez (2'(12'((16'd3857 & 1'h0))))
        2'b10, 2'b?0: begin
          z[(32'(unsigned'(2'h3)) % 3)] = ((((|z[(32'(unsigned'(z[(32'(unsigned'(z[0].f2[(0) + 2 -: 3])) % 3)].f2)) % 3)].f1[26:18]) ? 5'h10 : 6'd63) * (1'd1 + a0.m0[(32'(unsigned'(15'h4000)) % 12) +: 5])) ^ ((11'h7ff - 127'h0) >= 2'h1));
          z[(32'(unsigned'(32'shbe70e62d)) % 3)] = '0;
        end
        2'b00: begin
          z = {(1'h0 ? (~|14'sh0) : {16'hb988, 8'h80, 4'd1}), $countones(((9'h100 != 0) ? 5'h1 : 5'h0)), ((1'd0 + 15'd16384) - $signed(7'd96)), (16'd65535 | 3'd0)};
        end
        2'b1?: begin
          z[(32'(unsigned'(2'h3)) % 3)] = ((8'(14'h0) * ((6'h0 != 0) ? 31'h7a106fe : a0.m1.lo)) | 14'd8357);
          z[(32'(unsigned'(4'h0)) % 3)].f2 = z;
          z[(32'(unsigned'(9'h7a)) % 3)].f2[0:0] = ((12'h1 != 0) ? (7'sh0 | 6'h1) : (24'd1 >>> 9'h1ff));
        end
        2'b01, 2'b01: begin
          z[2] = ((10'h1fc != 0) ? 16'hbd0b : (a0 ^ 24'h73036f));
        end
      endcase
      z[(32'(unsigned'(3'd4)) % 3)] = ({1'sh0} < (11'd165 <<< 5'd1));
    end else if ((|15'h4207)) begin
      z[(32'(unsigned'(10'd1023)) % 3)] = (a0 & z);
      if (((a0 % (10'd206 | 10'd1)) > 16'hffff)) begin
        z = 1'h0;
      end else begin
        z = 16'(1'h0);
        z = '1;
      end
      if ((^((1'd1 & z) | 16'(7'sh40)))) begin
        z[0].f0[(32'(unsigned'(1'd1)) % 2)] = {3{a0.m0}};
      end else begin
        z[(32'(unsigned'(a0)) % 3)].f0[1:1] |= $signed(13'(13'd4096 ** 3));
        z = (200'h2c79426554603a3183eb286fdf15e88adb5a66306b28d66f5a * 8'sd1);
        z[0] = '{f0:{{14'd16383, 5'h1c}, (12'h1 << z[0].f0[1:1])}, f1:{1'((z ^ 13'h0))}, f2:{(13'sh10ca ~^ 3'd6), ((15'd23555 <<< z[(32'(unsigned'(11'd2047)) % 3)].f1) & (32'sh1 - 9'h0))}};
      end
    end
    return 1;
  endfunction
endpackage
import pk::*;
module m0 #(parameter int W = 8) (input logic clk, input logic rst_n, input logic clk2,
  input logic [15:0] in0, input logic in1 [3], input logic signed [32:0] in2, input n0_t in3, input logic [2:0][7:0] in4,
  output logic o0, output logic [8:0] o1, output logic [31:0] oh);
  logic [W-1:0] r7;
  n0_t r8 [5] = '{default:'0};
  logic [4:0] r9 [4] = '{default:5'h10};
  logic k10 = 1'h1;
  s0_t k11 = 205'hbf1e67bff64ff996e1a37acbfbfac86cc3616f7c423688740b7;
  logic w12;
  n0_t x13 [5];
  n0_t y14 [5];
  n0_t y17 [5];
  n0_t y20 [5];
  logic [31:0] y23;
  logic gen_l = 0;
  wire gclk;
  always_ff @(posedge gclk) begin
    if ((&32'((~|15'h0)))) begin
      r9[3][(32'(unsigned'(y23[5:5])) % 3) +: 3] <= 16'((y20[2] * pk::K2) ** 0);
      r9[3][0 +: 2] <= (pk::K2 < 7'sh7f);
      r9[3] <= ((&$signed(r7)) ? ((-w12) >> 3'h4) : (((^r9[0]) ? 4'd0 : w12) << r9[in2[21:20]][(32'(unsigned'(r8[(32'(unsigned'(10'sh23f)) % 5)].m1)) % 5)]));
    end else if ((&(6'd0 >> 7))) begin
      r9[3][(32'(unsigned'(w12)) % 5)] <= r8[(32'(unsigned'((w12 ^ x13[(32'(unsigned'(r7)) % 5)]))) % 5)];
      r9[3][r7[6:6] +: 4] <= y20[(32'(unsigned'((4'hf & 4'shf))) % 5)];
    end else begin
      r9[3][in0[8:7] +: 2] <= (6'd0 > 10'd1);
      r9[3][(32'(unsigned'(6'd0)) % 5)] <= $signed(({(4'h0 - 15'd28931), 2'h2, ((|y14[(32'(unsigned'(y23)) % 5)]) ? 16'hffff : y23[28:11])} ^ (16'shb6e9 - 9'(pk::K2))));
    end
  end
  always_latch if (!clk) gen_l <= (&(-((&3'h4) ? y17[(32'(unsigned'(in2)) % 5)].m2 : w12)));
  always_ff @(posedge clk) k10 <= k10;
  assign oh = 32'(r7) ^ 32'(k10) ^ 32'(k11) ^ 32'(^w12) ^ 32'(y23);
  assign y20 = x13;
  always @(posedge clk) begin
    case (5'(({r8[(32'(unsigned'(12'sh630)) % 5)], 6'h1, y23} >>> 36)))
      5'd1, 5'd10, 5'd22: begin
        r7[3:0] <= {{$signed((y17[(32'(unsigned'(y14[(32'(unsigned'(y14[3].m3)) % 5)])) % 5)].m1 | y14[3])), (14'h2000 * x13[(32'(unsigned'(r8[(32'(unsigned'(3'd1)) % 5)])) % 5)]), (4'h4 - in2), ((3'sh7 & 4'sd1) & (!y23[y23[7:3]]))}, ((~|1'h1) ? pk::K2 : ({4{y23[18 +: 7]}} - ((y14[(32'(unsigned'(16'd65535)) % 5)] != 0) ? 31'd127352346 : y17[1].m3[in2[27:26]])))};
        r7 <= 63'h6e0ae9c578ecdafc;
      end
      default: begin
        r7[4 +: 1] <= 31'(((13'sd5619 ~^ 4'h1) - (x13[4].m3[in2[10:9]] ^ r9[2])));
        r7[3 +: 2] <= $signed(9'h1ff);
        r7[2:2] <= ((~y20[4].m2) ^ (1'h1 ^ 14'd1));
      end
    endcase
    r7 <= (($unsigned({3{x13[(32'(unsigned'(k11.f0)) % 5)].m3[y23[4:3]][y23[2:1]]}}) >>> (6'h2f ^ 13'd0)) > (($signed(96'h1) == (r7[y23[30:28]] | y17[1].m1)) * ((^4'h2) ? in1[0] : (3'h7 !=? 3'b11?))));
    case (5'(((1'sh0 - r8[(32'(unsigned'(4'h8)) % 5)].m0) & ((|in0[3:2]) ? in1[(32'(unsigned'(y17[(32'(unsigned'(7'h0)) % 5)].m3[in2[29:28]])) % 3)] : 1'sh1))))
      5'd0, 5'd23: begin
        r7[(32'(unsigned'(y20[0])) % 5) +: 4] <= ((((14'h1fe >= k10) ^ (y23[17:11] >> 5)) ^ (8'(pk::fn1(y23[26:17])) ==? 8'b0000??1?)) + ({72'h1, (2'h0 ==? 2'b00), 9'd79, 10'h61} >> ((|14'h1) ? y14[(32'(unsigned'(y14[(32'(unsigned'(w12)) % 5)])) % 5)] : r8[(32'(unsigned'(w12)) % 5)].m0)));
        r7 <= {(10'd0 < 16'sd1), r8[1], $onehot0(y20[(32'(unsigned'(15'sh7fff)) % 5)].m0)};
      end
    endcase
    r7[1 +: 2] <= (((|r9[r7[2:1]][(0) + 4 -: 5]) ? 6'h2e : pk::K0) << y20[0].m1);
  end
  assign x13[3] = $unsigned({(y14[4].m0 < in3.m2[in0[10:8]]), 8'h1});
  always_ff @(posedge gclk) begin
    priority case (((y17[0] !=? 16'b??11?001??11110?) ^ (9'h100 != 14'h0)))
      1'd0, 1'd1: begin
        r9[1][0] <= ($onehot($unsigned(3'h0)) ^ ((^11'h1) ? (4'hf / (y20[3].m2[y23[18:16]] | 2'd1)) : x13[(32'(unsigned'(x13[(32'(unsigned'(1'h1)) % 5)])) % 5)].m1));
        r9[1][2:2] <= {2{(y20[(32'(unsigned'((in4 <= 1'd0))) % 5)] ==? 16'b0??1?10???0?1000)}};
        r9[1][(32'(unsigned'(5'h1b)) % 5) +: 1] <= (y14[(32'(unsigned'(k10)) % 5)] < 2'sh1);
      end
      default: begin
        r9[1][0 +: 5] <= ((17'(in1[2]) - ((&pk::K2) ? {k11.f2, w12, w12, pk::K1} : ((|pk::K1) ? y17[(32'(unsigned'(65'h47e218f6917a6a6e)) % 5)] : 16'h1))) - (|((in0[(32'(unsigned'(x13[(32'(unsigned'(y14[(32'(unsigned'(in0[0])) % 5)])) % 5)].m3[y23[27:26]])) % 11) +: 6] | r9[3]) != {8'h80, w12, in1[(32'(unsigned'(w12)) % 3)], 12'd4095})));
        r9[1][(32'(unsigned'(in2[((32'(unsigned'(x13[(32'(unsigned'(32'hffffffff)) % 5)].m0[3:0])) % 18)) + 15 -: 16])) % 5)] <= '0;
        r9[1] <= {r9[r7[4:3]], y17[(32'(unsigned'(2'(r9[2]))) % 5)]};
      end
    endcase
  end
  assign gclk = clk & gen_l;
  assign o0 = 16'(({w12, in4[0], 13'd2506} | $signed(2'h3)));
  always_ff @(negedge clk2) begin
    r8 <= ((&y17[(32'(unsigned'(k10)) % 5)].m2) ? y17 : y14);
  end
  assign o1 = (((r9[2][(32'(unsigned'(6'd0)) % 5)] + k10) - {in2, r8[(32'(unsigned'(w12)) % 5)], 1'h1, 7'sh0}) ~^ ((y17[4] ^ r7[y23[18:16]]) * r9[0][(32'(unsigned'(r8[4])) % 5)]));
  assign x13[0] = $countones(x13[3].m0[1]);
  assign w12 = ({r9[in0[10:9]][(32'(unsigned'(in4)) % 3) +: 3], ((&16'h0) ? 11'd1745 : 13'd8191), k10, 1'h1} * ((~|12'h0) ^ (in3.m3[in2[16:15]] ^ 2'd1)));
  always_ff @(posedge clk or negedge rst_n) if (!rst_n) k11 <= 205'hbf1e67bff64ff996e1a37acbfbfac86cc3616f7c423688740b7; else k11 <= k11;
  assign x13[4] = ($signed(((|11'h214) ? 11'h1 : 16'h0)) + ((15'h1 >> 2'h0) ^ (|r8[(32'(unsigned'(pk::K2)) % 5)].m3)));
  assign x13[2] = ((r8[(32'(unsigned'(in0)) % 5)].m3 ^ in3.m3) ^ (in4[2][0:0] >> in2));
  always_comb for (int i19 = 0; i19 < 5; i19++) y17[i19] = x13[i19];
  assign y23 = 32'(x13[0]) ^ 32'(x13[1]) ^ 32'(x13[2]) ^ 32'(x13[3]) ^ 32'(x13[4]);
  always_comb for (int i16 = 0; i16 < 5; i16++) y14[i16] = x13[i16];
  always_ff @(posedge gclk) begin
    case (5'(({3{y23[(32'(unsigned'(13'h63)) % 18) +: 15]}} - (w12 ^ 16'h0)))) inside
      5'b?11??, 5'b?011?: begin
        r9[2] <= ($signed(y17[1]) !=? 16'b10?0????10?111?0);
        r9[2] <= (((y17[(32'(unsigned'(in0[in2[3:0]])) % 5)] >> 5'(15'd16384)) << 15) - (y14[4].m0[r7[3:0]] ? (y17[(32'(unsigned'(r8[(32'(unsigned'(in1[1])) % 5)].m1)) % 5)] >= y17[4]) : 17'(pk::K2)));
        r9[2][(32'(unsigned'(pk::K0)) % 3) +: 3] <= ((^pk::fn4(3'h7, '{hi:y14[0], lo:in2[22:16]})) ? 16'(((in0 % (w12 | 1'd1)) !=? 16'b???1??01???10?10)) : 16'(((&6'h3f) + (in0 - 13'h710))));
      end
      5'b??00?, 5'b100??: begin
        r9[2][(32'(unsigned'(in3)) % 5)] <= 128'hffffffffffffffffffffffffffffffff;
      end
      5'b010?0, 5'b?1?00: begin
        r9[2][w12 +: 4] <= (((in0 + x13[(32'(unsigned'(8'hff)) % 5)].m2) << in4) ^ {y20[(32'(unsigned'(3'sh4)) % 5)].m2[y23[25:23]][y23[25:25]], (y14[4].m0[y23[12:9]] + in1[(32'(unsigned'(w12)) % 3)])});
        r9[2] <= 13'd2418;
        r9[2] <= pk::K2;
      end
    endcase
    r9[2][2:1] <= ((((7'd1 << 6'sh1) ^ (y14[0] >= in2[(32'(unsigned'(y23[15:11])) % 33)])) >= pk::K2) | ({4{{3{in4[(32'(unsigned'(w12)) % 3)]}}}} + ((y20[(32'(unsigned'(y17[(32'(unsigned'(1'd0)) % 5)].m0[r7[5:2]])) % 5)].m1 * in4[0]) <<< r7)));
    priority case (((w12 !=? 1'b0) != (~&r7)))
      1'd1: begin
        r9[2][r7[5:4] +: 2] <= (y20[(32'(unsigned'(in3)) % 5)].m1.lo >> 5'(pk::K1));
        r9[2] <= (2'd3 * ((|9'h97) ? ((&r7) ? r8[2] : x13[(32'(unsigned'(129'h0)) % 5)]) : (y14[2].m1.lo[(32'(unsigned'(in4[1])) % 6) +: 10] / (32'd1 | 32'd1))));
        r9[2] <= $onehot($countones(y20[2].m0[in0[4:1]]));
      end
      1'd0: begin
        r9[2][(32'(unsigned'(5'h10)) % 5)] <= (13'hf44 + 14'd12427);
      end
      default: begin
        r9[2] <= (unsigned'(11'sh7ff) inside {11'd1366});
        r9[2][(32'(unsigned'(17'h1ffff)) % 5)] <= ((y23 >>> 5'((31'h6233d87a >>> 14))) >>> 11);
        r9[2][3:3] <= ({(6'd63 >> 5), (127'(y20[(32'(unsigned'(r9[2][4])) % 5)]) + (12'd1728 + in0[2:2]))} ^ (((10'sh200 >>> 1'h0) | (y14[(32'(unsigned'(y14[(32'(unsigned'(y17[(32'(unsigned'(in4)) % 5)].m0[y23[24:21]])) % 5)].m2[in0[3:1]][r7[6:6]])) % 5)].m2[7] <= r9[in0[10:9]])) > $signed({3{12'h646}})));
      end
    endcase
  end
  always_ff @(posedge gclk) begin
    if ((|{in3, ((|200'shbe2835f77a488b29b6d4dcccf9f20f05149f8d3cc6eff0d00b) ? 11'hf2 : k11), 2'd0, 14'h207d})) begin
      r9[0][(32'(unsigned'(r7)) % 3) +: 3] <= {y20[(32'(unsigned'(in1[1])) % 5)].m1.lo, 9'h0};
      r9[0] <= 8'(((|32'd2844342372) ? ((|k11) ? y14[3].m3[in0[15:14]] : y23[in2[12:8]]) : pk::K2));
    end
    r9[0][4:2] <= ((((14'd11176 >> 2'h1) <<< 5'(16'h82e0)) - ((&8'h70) ? ((y17[(32'(unsigned'(pk::K0)) % 5)] != 0) ? r9[1][2:1] : 14'h0) : (6'd36 < r9[in2[32:31]]))) != (11'shc2 <= in4));
    begin
      automatic s0_t [2:0] v24 = '0;
      void'(pk::tk6((14'h3574 & (r7 * y23)), v24));
      v24[(32'(unsigned'(v24[(32'(unsigned'(w12)) % 3)].f0[1])) % 3)] = (((v24 <= 9'd167) - {in1[(32'(unsigned'(w12)) % 3)], in0}) >>> 8);
      r9[0][2] <= {{4{(y20[(32'(unsigned'(y14[(32'(unsigned'(r9[r7[1:0]][1:0])) % 5)].m0)) % 5)] - x13[(32'(unsigned'(pk::K2)) % 5)])}}, y20[(32'(unsigned'(v24[1].f0)) % 5)].m2[in2[32:30]][w12 +: 1], (3'd1 - k10), {6'h1, r9[2], x13[(32'(unsigned'(y20[4])) % 5)]}};
      r9[0][4:1] <= y14[(32'(unsigned'(((v24[(32'(unsigned'(1'h1)) % 3)].f2 ^ v24) + {4'sd0, v24[0], pk::K2, y23[16:2]}))) % 5)].m2[in0[6:4]];
      r9[0] <= (((^y23) ? (v24[(32'(unsigned'(v24)) % 3)] >> y14[(32'(unsigned'(v24)) % 5)]) : pk::K2) >> 5'((v24 ~^ in3)));
    end
  end
  always_comb begin
    x13[1] = (y20[2].m1.hi == 1'd1);
  end
endmodule
module m1 #(parameter int W = 33) (input logic clk, input logic rst_n, input logic clk2,
  input h0_t in0 [3], input logic [3:0] in1, input logic [11:0] in2, input n0_t in3, input s0_t in4,
  output logic [3:2][7:0] o0, output u0_t o1, output logic [31:0] oh);
  byte r25 [16] = '{default:8'sh80};
  logic signed [23:0] r26;
  n0_t r27 [100] = '{default:'0};
  logic [126:0] r28;
  h0_t r29 = '{hi:1'sd1, lo:15'd4119};
  logic [1:0] w30 = '0;
  logic [31:0] x31;
  logic [31:0] y32;
  logic [31:0] y33, y33_;
  logic [16:0] y35;
  logic [14:0] y36;
  logic nclk = 1;
  logic q38;
  logic [15:0] q39;
  int q40;
  logic q42 [5:7];
  logic q43;
  logic q44;
  logic [7:0] q45;
  logic q46;
  logic [23:0] q47;
  logic [7:0] q48;
  logic q50 [2:0];
  logic q51;
  logic [1:0] q52;
  logic [6:0] q53;
  logic [39:0] q54;
  task automatic do57();
    r28 <= ((r25[7] - q52) ^ (q43 ~^ u49.x13[(32'(unsigned'(q51)) % 5)]));
    for (int i56 = 0; i56 < 4; i56++) begin
      r26 <= q51;
    end
    r26 <= 65'h1;
    {r26, r28} <= (({pk::K2, 7'h1a, q52[1:0], u49.x13[(32'(unsigned'(q54)) % 5)].m1} != 0) ? ((q51 ~^ q52) | r29.lo[6:6]) : (in1 % ((u49.x13[(32'(unsigned'(6'sd63)) % 5)].m0[q53[3:0]] ~^ in3.m2[in2[7:5]]) | 2'd1)));
  endtask
  assign q50 = '{u41.y14[3].m1.lo, {in3.m1.lo[2], 9'h1ff, 13'd5053}, (q48 <<< 1)};
  assign o0 = in3.m3[q54[25:24]];
  always_ff @(posedge clk) begin
    foreach (r27[i55]) begin
      r27[i55] <= $signed(((&(q54[33:27] + in1[0 +: 4])) ? $unsigned(in4.f2) : {(q52[w30[1:1]] <<< 5'(i55)), (q52[1] ? i55 : i55), (r26 - q47), $signed(i55)}));
    end
    r29.lo <= {2{u41.r9[0][0 +: 4]}};
    if (((1'h1 * q39[(0) + 0 -: 1]) <<< 2)) begin
      r29.lo[6:5] <= (((|5'd1) ? (q46 ^ q40) : (200'sh0 ^ x31)) | 11'sd1);
      r29 <= pk::K0;
    end
  end
  assign q54[39:36] = ((^u41.y14[(32'(unsigned'(1'h0)) % 5)].m0[8:1]) ? (u41.r9[q39[2:1]][1:1] & q46) : (q48[(q48[5:4]) + 4 -: 5] ^ q40));
  always_ff @(negedge clk) begin
    do57();
  end
  assign o1 = '{f0:((13'sh12d7 <= u49.x13[1]) | u49.x13[(32'(unsigned'(14'h2043)) % 5)].m1.hi), f1:($countones(7'd0) - (r26[(32'(unsigned'(q51)) % 24)] + 13'sd2947)), f2:((u41.y14[(32'(unsigned'(3'h0)) % 5)].m1 + in0[0]) % ((~|u49.x13[(32'(unsigned'(4'sh3)) % 5)]) | 1'd1)), f3:1'(10'hc9)};
  assign y32 = y33_;
  always @(clk) nclk = ~clk;
  m0 #(.W(9)) u37 (
    .clk2(clk2),
    .clk(1'b0),
    .in3(16'd0),
    .in4(in2),
    .in2(16'h0),
    .in0((r27[(32'(unsigned'(r29)) % 100)].m3 ~^ 4'd7)),
    .o0(q38),
    .rst_n(rst_n),
    .in1('{{10'd268, w30, 12'd1804, 16'hffff}, (|11'h400), (-14'h2000)}),
    .o1(q39),
    .oh(q40));
  always_comb begin
    x31[31:15] = 1'h0;
  end
  always @(posedge clk) if ((&(in4 - (!r27[47])))) begin
    case (unsigned'(5'(r27[(32'(unsigned'({in3, in3, in1[2:0]})) % 100)].m1.hi)))
      5'd0, 5'd2: begin
        w30[1:0] <= 32'((in2[9:9] + 33'sh1));
      end
      5'd29, 5'd30: begin
        w30[0 +: 2] <= 16'sh59f2;
        w30[1:0] <= $signed(16'h1);
      end
      5'd26: begin
        w30[in2[0:0] +: 1] <= ((&(((r26 != 0) ? in2 : r29) >> 7)) ? (((1'h1 * 1'h1) + {4{in2[2:2]}}) - ({r26, r27[(32'(unsigned'(2'h3)) % 100)].m1, in2} * (9'h11d << 5'(r26)))) : {(5'd16 !=? 5'b101?0), $onehot(r27[(32'(unsigned'(r26)) % 100)].m2[r26[4:2]][(r28[115:115]) + 0 -: 1]), ((in1 >= 11'h1) ^ r28), ((r26[18:7] != 0) ? in3 : r27[(32'(unsigned'(3'd4)) % 100)].m0)});
        w30[0:0] <= {10'h102, (8'(8'((r25[10] / ((31'd0 >> r27[59].m3[1][1]) | 31'd1)))) inside {8'b??0?1110, 8'h16, 8'b?0?01?10, 8'b?????0?1}), (!31'((in4 < r27[(32'(unsigned'(r27[(32'(unsigned'(6'h1b)) % 100)])) % 100)].m0))), (r26[5:1] << 5'(in2))};
      end
      5'd25: begin
        w30[0 +: 2] <= (~{4'h8, 1'h1});
        w30 <= (((~|(14'd1914 - 7'd32)) & r26[(32'(unsigned'(16'(1'h0))) % 17) +: 8]) & (((&r29.lo) ? 63'(in4.f2) : (5'h1a << 4)) ^ ((16'hffff & r28[24]) - pk::K0)));
      end
      5'd8: begin
        w30[0:0] <= (((r29.lo ^ 6'h0) % ((-8'sh1) | 8'sd1)) & (1'((9'h1 < r27[(32'(unsigned'(pk::K1)) % 100)])) inside {1'd0, 1'h1}));
        w30 <= 9'd511;
      end
    endcase
  end
  always_ff @(negedge clk2) begin
    if ((^(pk::fn1(q53) - q44))) begin
      r25[q45[5:2]] <= (q53[(q45[6:5]) + 3 -: 4] % (u41.k11.f0 | 2'd1));
      r25[q54[9:6]] <= ((8'h86 != 0) ? {4'd8, u49.x13[4], u49.k10, 8'd219} : {7'd127, 11'd439, q46});
    end else if ((|((q40 - in0[(32'(unsigned'(u49.k10)) % 3)]) + {15'd21891, u49.k10, q45, q45}))) begin
      r25[q54[20:17]] <= (pk::fn1(5'h12) >= (^y32[30]));
      r25[in2[8:5]] <= (w30[in2[4:4]] + 7'h1);
      r25[q53[3:0]] <= r28;
    end else if (({r27[22].m2[q54[7:5]], 9'd130, 17'd0} != 0)) begin
      r25 <= r25;
      r25 <= r25;
    end else if ((^(((q53 != 0) ? 3'h7 : pk::K1) * {2{14'sh15a6}}))) begin
      r25[q39[9:6]] <= '1;
      r25[1] <= ({5'd3, q54, q40, q39} ^ ((&q53) ? q53 : 65'h0));
    end else if ((((q46 - q45) | 7'(u49.k10)) != 0)) begin
      r25 <= r25;
      r25 <= '{((!7'(q51)) ^ ((q53 << 4) ^ (9'd102 == pk::K2))), $unsigned((1'((pk::K0 ^ u49.k10)) inside {[1'd0:1'd1], 1'b?})), 4'hd, (((in1[y32[21:20]] || q54[(32'(unsigned'(1'h1)) % 40)]) ^ 24'h1) < 6'h0), ($countones({q51, q54}) + pk::K1), 130'({13'sd5495, (in4.f1[(32'(unsigned'(8'd128)) % 200)] < in1[0 +: 4])}), (8'((q40 == q53)) << (q46 <<< q44)), 1'h1, (((q53[0:0] % (2'h1 | 2'd1)) > (q45 - q53)) | {(u49.x13[(32'(unsigned'(q53)) % 5)] - q54), (pk::K0 ^ 6'sd0)}), '1, {3{{12'hfff, u49.x13[(32'(unsigned'(11'sh1)) % 5)].m0[14:6]}}}, {(8'({u41.y14[(32'(unsigned'(pk::K2)) % 5)], y32, q54, r29}) ==? 8'b?1?10110), ((~15'h79b5) < (q40 > 13'h1))}, q53, ({5{{u49.x13[(32'(unsigned'(7'sh40)) % 5)].m0[1:0], q52, 3'h4, 10'he8}}} ~^ (32'(11'h1) >>> 5'(6'd63))), 8'(({9'sh1ff, q51, q54, q48} & (10'h200 + 16'h48a8))), (((u49.k10 <<< 1) + (11'sh496 + u41.y14[2])) - $unsigned((in3.m2[6] + q43)))};
    end
    if (((q51 | 32'h80000000) < 17'(q53[3]))) begin
      r25 <= '{{r28, pk::K0, (1'd1 ? 10'sd1 : 16'hb34c)}, (1'(r29) * (q51 ? q51 : r29)), {5{(q44 * w30[0:0])}}, ((q52[0:0] & 4'd1) ~^ $countones(in3)), {10'h330, u41.r9[2]}, ((q40 < 11'sh7ff) == {pk::K0, 14'h3edd, 15'd32767}), (((&13'h1638) ? 100'shfffffffffffffffffffffffff : u41.k11.f2[0]) - {10'd1023, u49.x13[0], q46, 9'h6f}), ((|u49.x13[2]) ? {3{pk::K0}} : (q53[4:4] ? 16'd1 : r28)), {q45[0 +: 8], {2{8'h80}}, 2'sh1}, ((|q47[11:9]) ? (q53 - u49.k10) : $countones(in4.f0)), (pk::K0 == (q52 | 10'h1)), ((2'sd2 & 33'hb7eb64ea) ^ r29.hi), ((q51 - in0[2]) * {q43, q39, y32[q47[13:9]]}), ((u49.x13[(32'(unsigned'(u49.x13[(32'(unsigned'(12'sd3592)) % 5)].m1.lo[q46 +: 14])) % 5)] ^ 8'h4e) & (q43 & 10'd512)), ((1'h0 >>> 0) ~^ (1'sh1 ^ 31'sh10d44b7f)), pk::fn1(q45[6:0])};
    end
    r25[q54[39:36]] <= (^$unsigned((~|{pk::K0, u49.k10})));
    r25[r26[10:7]] <= (((7'd64 != 0) ? q52 : 12'hd17) != (q51 ~^ (1'h1 ? pk::K1 : 3'h2)));
  end
  assign x31[14:0] = ((in0[(32'(unsigned'(r29.lo)) % 3)].lo[8:7] != 0) ? (11'h77a >= in0[(32'(unsigned'(4'h1)) % 3)].lo[(32'(unsigned'(y35[15:3])) % 15)]) : {15'd1, 6'h0});
  always @(posedge clk) if (!((&(in4 - (!r27[47]))))) begin
    if ((&$signed(((|r28) ? 12'h0 : 14'h937)))) begin
      w30[in1[1:1]] <= (r27[(32'(unsigned'(r25[r26[12:9]])) % 100)] ^ 16'sd65535);
    end else if ((((1'sd1 & in0[0].hi) ^ $countones(5'h1)) != 0)) begin
      w30[0:0] <= {r27[(32'(unsigned'(r28[119])) % 100)].m0[(32'(unsigned'(r25[in2[9:6]])) % 7) +: 10], in4};
      w30[in1[0:0] +: 1] <= (~in2);
      w30[in1[1:1]] <= (r28 >= 16'hffff);
    end else begin
      w30 <= {((^r28) || (^9'h179)), (-((&in4.f2) ? 8'd97 : r26[10:3]))};
    end
    casez (2'(((^13'sh1) - 10'(r28[27:18] ** 2))))
      2'b?0, 2'b0?: begin
        w30[0 +: 2] <= ((|((^pk::K1) ? pk::K1 : in1[3])) ? (8'(((|r25[in2[5:2]]) ? r25[r28[101:98]] : in2[8:6])) inside {[8'd59:8'd172], 8'b?0??01??, [8'd208:8'd221]}) : ((|r27[32]) ? (in2 <<< 5'(r28)) : (4'h8 > r29)));
      end
      2'b?0: begin
        w30[0:0] <= (in3 * in1);
      end
      2'b01: begin
        w30[0:0] <= pk::K0;
        w30 <= ((r29.hi + r27[(32'(unsigned'(r26[9:0])) % 100)].m2) + (7'h75 % (8'sh1 | 8'sd1)));
      end
      2'b?1: begin
        w30[in2[1:1]] <= '0;
        w30[in2[1:1] +: 1] <= ((3'({<<{3'd4}}) | 1'd0) >>> 0);
      end
      2'b?0, 2'b??: begin
        w30 <= $clog2(in4);
      end
      default: begin
        w30[1] <= {((r25[in2[10:7]] > 7'h4a) + (r27[(32'(unsigned'(32'sd2284745752)) % 100)] <= pk::K0)), (8'he7 >>> r25[10])};
        w30 <= ((in0[2] % (16'h7663 | 16'd1)) ~^ ((&in2[8:5]) ? r25[in1[3:0]] : r27[11].m2));
        w30[r26[18:18]] <= (r27[(32'(unsigned'(((in3.m3[3] != 10'h0) | $onehot(r27[(32'(unsigned'(16'sh9349)) % 100)].m1.hi)))) % 100)].m2[6] + (((5'hb >>> 1) != 0) ? ((3'd5 <<< 4) - {5{1'h1}}) : ((&6'h0) >= (7'h4b << 5'(16'd65535)))));
      end
    endcase
    if ((~&((^11'h52f) ? 8'h80 : in3))) begin
      w30[in2[6:6] +: 1] <= ((!1'h1) ^ (16'h1 ^ r25[r28[17:14]]));
    end
  end
  m0 #(.W(13)) u41 (
    .oh({q47, q48}),
    .clk(nclk),
    .in2(((2'sd3 | r26[(32'(unsigned'(q39[in2[5:2]])) % 24)]) ~^ (in0[(32'(unsigned'(pk::K2)) % 3)].lo[(32'(unsigned'(q40)) % 15)] >= q39))),
    .in4(((|q39) ? (w30[1] ? y32[8] : q39) : w30)),
    .rst_n(rst_n),
    .o1({q45, q46}),
    .in3(16'hdd20),
    .in0('0),
    .clk2(clk2),
    .in1(q42),
    .o0({q43, q44}));
  assign oh = 32'(r26) ^ 32'(^r28) ^ 32'(r29) ^ 32'(w30) ^ 32'(x31) ^ 32'(y32) ^ 32'(q38) ^ 32'(^q39) ^ 32'(q40) ^ 32'(q43) ^ 32'(q44) ^ 32'(^q45) ^ 32'(^q46) ^ 32'(q47) ^ 32'(q48) ^ 32'(u41.k11) ^ 32'(q51) ^ 32'(q52) ^ 32'(q53) ^ 32'(q54) ^ 32'(u49.k10);
  assign y33 = x31;
  assign y36 = y32[14:0];
  m0 u49 (
    .in3((65'(r25[q47[16:13]]) <= $unsigned(u41.y14[(32'(unsigned'(4'd4)) % 5)].m2[q39[13:11]]))),
    .o1({q52, q53}),
    .clk2(clk2),
    .o0(q51),
    .rst_n(rst_n),
    .in2((12'(1'h1) & (2'sh0 == 1'h1))),
    .in0((~w30[x31[8:8]])),
    .oh(q54[35:4]),
    .in4(((q44 == y32[(32'(unsigned'(13'h1c8f)) % 29) +: 4]) <= (5'd1 != q43))),
    .clk(clk),
    .in1(q50));
  assign q54[3:0] = {4{(8'd210 / (12'd2048 | 12'd1))}};
  always_comb for (int i34 = 0; i34 < 32; i34++) y33_[i34] = y33[i34];
  assign q42 = '{(r29.hi + in4.f0[0 +: 2]), w30, $signed(in0[0])};
  assign y35 = x31[31:15];
endmodule
module dut #(parameter int W = 16) (input logic clk, input logic rst_n, input logic clk2,
  input logic [W-1:0] in0, input s0_t in1,
  output logic [11:0] o0, output logic [2:0][7:0] o1, output logic o2, output logic signed [3:0] o3, output logic [31:0] oh);
  logic [5:8][8:0] r58 = 36'h672ccec4c;
  logic [1:0] r59 = 2'h3;
  logic [7:5][7:0] r60 = '0;
  logic [5:12] r61 = 8'h0;
  logic dclk = 0;
  logic [1:0] dcnt = 0;
  h0_t [2:4] c72 [4];
  logic signed [W-1:0] c78;
  logic [31:0] w80;
  logic [30:0] c81;
  logic [5:36] c83;
  u0_t w84;
  logic [31:0] y85;
  h0_t q87 [0:2];
  logic [3:2][7:0] q88;
  u0_t q89;
  logic [39:2] q90;
  h0_t q92 [1:3];
  logic [3:2][7:0] q93;
  u0_t q94;
  logic signed [31:0] q95;
  task automatic tk62(input n0_t a0, input logic [6:0] a1, input logic [1:0][7:0] a2, inout logic [8:0] z);
    z = (2'((2'h1 >>> 1)) inside {[2'd2:2'd3], 2'b0?});
    z[(32'(unsigned'(7'h1)) % 9)] = {(5'h8 + z), ((a1[(32'(unsigned'(1'h0)) % 7)] | 16'hffff) * (z ~^ 8'd73))};
    case (5'(8'((~|8'h1))))
      5'd16, 5'd18, 5'd3: begin
        for (int i63 = 0; i63 < 4; i63++) begin
          z[(32'(unsigned'(a2)) % 6) +: 4] = (((|9'h1ca) ? a1[3:3] : 11'h24d) ^ {64'h0, 32'hffffffff});
          z[i63 +: 6] = 3'h7;
        end
        z[(32'(unsigned'(32'sd4294967295)) % 9)] = (14'h0 >>> 5'(a2));
      end
      default: begin
        z = (((12'd0 + 1'h1) - (6'sh5 & a0.m0[(32'(unsigned'(13'h1000)) % 16)])) << 5'((13'd1 << 9)));
        z = {{(31'd645598561 | 4'd1), (10'd0 != 6'h20)}, ((7'(7'd1) inside {7'h79}) | (z >> 200'ha0abd041a9964d81582fce4a9f0c9ef36ae7d2775a379329f3)), (|(~14'sh2162))};
      end
    endcase
    z = ((24'h85c2e0 !=? 24'b1?0?10?010?0?0???1?10111) >= ((|(a0 ~^ z)) ? 4'((15'sh7fff ^ 3'h3)) : $signed((10'd512 / (13'h0 | 13'd1)))));
  endtask
  task automatic tk64(input logic [3:0][2:0] a0, input h0_t a1, input logic [32:1] a2, output logic [3:0][0:0] z);
    z = ((^17'd131071) ? ((|a0) ? 8'd20 : 5'd16) : 10'sh3ff);
    z = ((a1 != 0) ? 7'h66 : a1);
    z = ((((&9'd169) ? 10'd0 : a0) !=? 12'b??00?1101000) && (({a1, 15'sh4000} ^ (4'h0 ^ 2'd2)) != 0));
  endtask
  function automatic logic signed [6:0] fn65(input int a0);
    logic signed [6:0] res = 45'({in0, 13'h12e1, 16'sd44882} ** 3);
    if ((|in0)) begin
      if ((^4'(((^pk::K1) ? a0 : res[(1) + 5 -: 6])))) begin
        res[0 +: 7] = (((in0[4:4] ? in0[in0[11:8]] : 5'd1) - (in0[in0[10:7]] ? in0 : in0)) > {in0[(32'(unsigned'(a0)) % 7) +: 10], in0, {res[(32'(unsigned'(in0)) % 7)], in0, in0[2]}});
        res[0:0] = (13'h1000 / (in0[11:11] | 1'd1));
      end else begin
        res[(32'(unsigned'(in0[(32'(unsigned'(3'h2)) % 7) +: 10])) % 7)] = ($signed(a0) > $clog2(in0[2:2]));
      end
      res[0:0] -= ((in0[in0[3:0]] - in0[13:11]) ^ (1'sd0 <= 7'h28));
      unique case (5'(((16'h6935 >>> in0) >> in0[12 +: 1])))
        5'd9, 5'd3: begin
          res[5:1] = $unsigned(a0);
          res[6:5] = ((in0[2:0] & a0) - (in0[4:1] <= in0));
        end
        5'd19, 5'd22: begin
          res[(32'(unsigned'(in0)) % 7)] = in0;
        end
        5'd10: begin
          res[(32'(unsigned'(a0)) % 5) +: 3] = $unsigned({2{in0}});
          res[(32'(unsigned'(in0[in0[6:3]])) % 7)] = {((^(in0[14:10] + in0[2:0])) ? ((in0 + in0) > (res ^ res[(1) + 5 -: 6])) : ((&in0) ? ((&12'h290) ? in0[9:7] : a0) : (in0 > 5'd0))), 16'(({3{in0[in0[3:0]]}} & (in0 >>> 5'(in0))) ** 0)};
        end
      endcase
    end else if ((|2'(9'd330))) begin
      for (int i66 = 2; i66 >= 0; i66--) begin
        res = (i66 * in0);
        if ((!in0)) continue;
      end
      res &= in0;
    end else if ((|8'd0)) begin
      begin
        automatic int i67 = 0;
        do begin
          res[0 +: 7] = {24'(8'(in0[i67])), (1'({<<{in0[1 +: 1]}}) | 1'd0), in0};
          res = '0;
          i67++;
        end while (i67 < 3);
      end
      case (($unsigned(in0[in0[3:0]]) <= (~res))) inside
        1'b0, 1'b?: begin
          res = 72'((in0[4:4] ? in0[in0[9:6]] : in0));
        end
        1'b?, 1'b?: begin
          res[(32'(unsigned'(a0)) % 7)] = (15'h4000 & in0);
        end
        1'b?, 1'b1: begin
          res[0 +: 5] = pk::K1;
          res[(32'(unsigned'(a0)) % 7) +: 1] = (((pk::K0 - in0) << in0) ~^ ((in0 < in0[10 +: 5]) % ({in0[1:1], 4'h0, in0[(32'(unsigned'(in0)) % 6) +: 11], in0[8:7]} | 18'd1)));
          res = (((res[2:2] ? in0 : in0) != (in0 ~^ in0)) - ((res != 0) ? (in0 - in0[in0[10:7]]) : (pk::K2 == in0[8 +: 2])));
        end
        1'b0, 1'b0: begin
          res[3:1] = {$signed(in0[1 +: 8]), (in0 | in0[in0[15:12] +: 1]), 9'h1};
          res[(32'(unsigned'(in0)) % 5) +: 3] = 16'((((a0 * res) + (~&160'sh9a4dfb00ff585feb5b0eaab66f0f92c7cd93e28d)) <<< 10));
          res[4] = in0[in0[15:12]];
        end
        1'b0, 1'b0: begin
          res[0 +: 7] = (~in0[4:0]);
          res[5:0] = in0;
        end
        default: begin
          res += ((in0 != 0) ? $signed(a0) : (6'h0 >= res));
        end
      endcase
      res[5:2] = $signed(8'((in0[in0[14:11]] & in0[(32'(unsigned'(in0)) % 10) +: 7])));
    end else if ((^12'({2'h2, res, res[(32'(unsigned'(a0)) % 5) +: 3], in0}))) begin
      res[3:1] = ((&(pk::K0 + a0)) ? (~|(in0[1:0] < a0)) : (|in0[(32'(unsigned'(pk::K0)) % 9) +: 8]));
      begin
        automatic longint v68 = (|(in0[9] ? 65'h41baf506aba9a723 : in0[11:6]));
        v68 = (in0[in0[9:6]] << in0);
        res[in0[1:0] +: 4] = ((!{(in0 ==? 16'b010010??000?1?10), in0[in0[5:2]]}) && (|(v68 >> 46)));
      end
      res[(32'(unsigned'(9'h1ff)) % 7)] = ((((&in0) ? res : (in0 ^ in0[1])) > ((res ^ a0) ^ ((&a0) ? in0 : in0))) ~^ (17'($unsigned(17'(in0[1:0]))) inside {[17'd104881:17'd125373], 17'd65536, 17'b?0?11?000100??0?1}));
    end else begin
      begin
        automatic logic signed [7:0] v69 = $signed(((&16'h0) ? in0 : a0));
        res = $unsigned(in0);
      end
    end
    case (2'((((in0 != 0) || (&7'd127)) ~^ ((127'h223fca946ea1550010d083bbc231e940 != 0) ? in0 : in0)))) inside
      2'b10, 2'b10: begin
        res[4:4] = ((^(in0[11:3] ~^ (~in0))) ? a0 : ((5'(in0) + (pk::K2 - res[5:3])) - 16'((in0 - in0[6:5]))));
      end
      default: begin
        res = (8'((~a0)) !=? 8'b1?11110?);
      end
    endcase
    return res;
  endfunction
  function automatic logic [32:1] fn70(input logic [7:0] a0, input logic [16:0] a1, input logic [2:0][1:0] a2);
    logic [32:1] res = ((1'h1 >= 6'h1) + (~|9'h100));
    res[((32'(unsigned'(res)) % 23) + 1) +: 10] = (a2[2][0 +: 2] + ((10'h2d5 + 7'h40) <= ((res[26:11] ~^ 11'h400) ^ ((&9'h1ff) ? a0[4] : 72'h19c0c8b9735ca10e49))));
    if ((^200'hffffffffffffffffffffffffffffffffffffffffffffffffff)) begin
      if ((|({6'd0, 13'sh1fff, 5'h1, a1} + (!3'd7)))) begin
        res[20:14] -= (^(^10'h3a5));
      end
      case (4'(a1))
        4'd12, 4'd14: begin
          res = ((((|7'sh0) ? 17'(a0[((32'(unsigned'(8'd255)) % 4)) + 4 -: 5]) : (a0[(32'(unsigned'(16'd32768)) % 8)] >>> 0)) <= 32'((~|15'd1))) - 3'sh7);
        end
        4'd13, 4'd5: begin
          res[10:10] = (10'h122 ^ 5'hd);
          res = (16'({11'h59c, 4'd8, (7'sh7f + 100'hc75c11fa92241a403750bee4d)}) <= ((|16'h8000) ? (16'h7d30 * (a0 <<< 5)) : (a2[(32'(unsigned'(a1)) % 3)] >>> 0)));
          res[9:5] += ((a0[(32'(unsigned'(9'd0)) % 8)] - 7'd64) >>> 7);
        end
        default: begin
          res[((32'(unsigned'(2'h0)) % 25) + 1) +: 8] = (11'd1312 > 3'd3);
          res = 3'h3;
        end
      endcase
    end else if ((($countones(a0) - ((|11'h685) ? 10'd512 : a2)) != 0)) begin
      res = (a2 < ((16'd0 ^ 4'd5) > (10'h20a >= 2'h2)));
    end else begin
      unique case (1'((!a0)))
        1'd0, 1'd1: begin
          res[18:16] = (((^a0) && (12'hfff != 0)) << 5'(10'h200));
          res[13:3] ^= ({4{1'sh1}} <= (72'h9e8ed24ef01b9fef64 * 13'h1000));
          res[28:13] = ((15'sh7fff != 0) ? res : (4'sh0 > res[6]));
        end
      endcase
    end
    if ((|130'(15'h4b2c))) return 2'd3;
    return res;
  endfunction
  function automatic int co71(input logic [4:0] a0, input logic [7:0] a1, input logic [4:0] a2);
    logic [4:0] q[$];
    int z = 32'sd729313153;
    for (int i = 0; i < int'(a1[2:0]) + 1; i++) begin
      q.push_front(a0);
      if (a1[i]) q.push_back(a2);
    end
    q.insert(1, a2);
    if (q.size() > 2) q = q[1:$];
    q[0] = a0;
    foreach (q[i]) z = int'((z << 1) ^ q[i] ^ i);
    z = int'(z ^ q.size());
    return z;
  endfunction
  logic [7:0] kv102 = 8'd0;
  logic [16:0] kv103 = 17'h10000;
  logic [2:0][1:0] kv104 = '0;
  localparam logic [32:1] K101 = fn70(8'd0, 17'h10000, '0);
  initial #1 if (K101 !== fn70(kv102, kv103, kv104)) $display("CONST %m.K101");
  always_ff @(posedge clk) begin
    dcnt <= dcnt + 1;
    dclk <= dcnt[1];
  end
  always_comb begin
    c78 = r61[5];
    c78[(32'(unsigned'(r60[((32'(unsigned'(r61[(r61[9:11] + 5)])) % 3) + 5)][7:7])) % 12) +: 5] = r59[1:1];
    c78[2:2] = ({r58[7][(32'(unsigned'(15'sh0)) % 9)], 2'h0} >= (&in1.f2));
    c78[12:12] = (64'h52c5aef04fd11635 >>> 5'(8'hf5));
    for (int i79 = 2; i79 >= 0; i79--) begin
      c78 = i79;
      if ($signed(in1.f0[r61[6:6]])) break;
    end
    c83 = in0[r61[5:8]];
    c83 = ((5'd16 ==? 5'b1?1?0) ? {5{(pk::K0 | c78[((32'(unsigned'(r61[7 +: 3])) % 15)) + 1 -: 2])}} : $clog2((c81[(32'(unsigned'(12'h60f)) % 31)] - 15'sh4000)));
    priority case ((!32'(w80 ** 3)))
      1'd0, 1'd1: begin
        if (({2{17'd65536}} == (c78 * c81))) begin
          c83 = (6'd1 ^ c83[((32'(unsigned'(c83[8:25])) % 27) + 5) +: 6]);
        end
        case (3'({c81, 7'h6b, 1'h0})) inside
          3'b110: begin
            c83 = ((~&(r60 ~^ c83[7:20])) - ((13'h1fff !=? 13'b???0110?0??0?) <<< c83));
          end
          3'b00?, 3'b001: begin
            c83[5:8] = $onehot(w80[((32'(unsigned'(r61[((32'(unsigned'(5'd20)) % 3) + 5) +: 6])) % 20)) + 12 -: 13]);
            c83 = {r61[((32'(unsigned'(11'd1227)) % 6) + 5) +: 3], (7'd14 << 3)};
          end
          3'b?11, 3'b000: begin
            c83[((32'(unsigned'(c83)) % 14) + 5) +: 19] = {{5{((|r58[6]) ? (10'h3ff - 32'd2281910400) : (10'sh3ff >>> 5'(r60)))}}, ((~r59[0]) + (7'h7f + 2'h1)), (co71(c81[(32'(unsigned'(pk::K1)) % 31)], 12'hb24, 16'h0) <<< (4'd14 > r58))};
            c83[((32'(unsigned'(in0[c78[7:4]])) % 5) + 5) +: 28] = '0;
            c83[12:19] = w80[30:3];
          end
          default: begin
            c83[13:15] = ((({5{w80}} ~^ {3{r61}}) != 0) ? {31'(c81), ((c78 - r61) * (c72[c78[6:5]] != 2'h0)), 100'((r60[5] ^ in1)), ((^128'hf20822af0134dd28d54c4feea65f4867) ? (15'sh1 < 12'd4095) : (13'd8191 ~^ 8'd117))} : ((8'(8'({66'h0})) inside {8'b?0??01?1, 8'hf4}) ^ ((r58[7] >>> 9) + (~14'd0))));
            c83[((32'(unsigned'(in1.f0[1:0])) % 17) + 5) +: 16] = {5{(((^6'h0) ? (8'(8'(32'h542cc285)) inside {8'd79, 8'd48, 8'd79, 8'h1}) : $unsigned(12'hfff)) ~^ r58[8])}};
          end
        endcase
        if ((13'((c78[(1) + 12 -: 13] >>> 6)) inside {13'b01?0????110?1, [13'd4706:13'd7383], [13'd1296:13'd7399]})) begin
          c83[14:16] = (^((c72[w80[31:30]][((32'(unsigned'(10'sd53)) % 3) + 2)].hi & 16'h1) + $unsigned(in1)));
          c83 = {2'(7'sh40), 1'd1, c72[c81[18:17]], (c81[(32'(unsigned'(pk::K0)) % 31)] + 17'h14fd1)};
        end
      end
      default: begin
        if ((((r61[8] << 1) ^ (12'd1 + w80)) != 0)) begin
          c83[9:14] = ((|c78) ^ {{4{c78[((32'(unsigned'(c72[3])) % 13)) + 3 -: 4]}}, (r60[5][c81[30:28]] + r60[((32'(unsigned'(r58[(c83[16:17] + 5)])) % 3) + 5)][c83[6:8]]), ($countones(c83) >>> 29)});
          c83 = ((c83 + 3'd7) - (w80[21] + r58));
          c83[6:10] ^= (2'(16'd48809) - 13'h42d);
        end
        case (3'(((in1.f2 | pk::K0) * (24'd1525735 - r61)))) inside
          3'b0?0: begin
            c83 = ((9'(((&r61) ? 9'd4 : c81[16])) inside {[9'd447:9'd471], 9'h1ff, 9'b1100???0?}) ? (((8'(8'(127'h38b3598ee46ea8e341781e44b88ec47e)) inside {8'h1, 8'b????0?1?, 8'h5d, 8'b110?111?}) * 2'(4'h0)) > ((|8'h1) ? ((|r61) ? c83 : 5'h2) : (1'h0 ? 9'd1 : 66'h11d84f344acc3abae))) : ((r61[(0) + 10 -: 6] ^ (c78[8:4] ==? 5'b11111)) >= ((pk::K0 ^ c78[w80[20:17]]) + $signed(w80))));
            c83 = (19'(((in1.f1 != 0) ? r58[6][(32'(unsigned'(8'd128)) % 9)] : c83[9 +: 19])) inside {19'd0, 19'b??0?????1?11??0?1?1, 19'h7ffff, 19'd524287});
          end
          default: begin
            c83[(r61[6:10] + 5)] = (&c83);
          end
        endcase
      end
    endcase
    c83[(c78[11:7] + 5)] = ((((c78 <= 12'h1) + (11'h76d ^ 10'h2af)) != 0) ? fn65((c83[(r61[6:10] + 5)] ~^ c83)) : in0[4:4]);
  end
  always @(posedge clk) begin
    r59 <= ({c78, pk::K0, 1'sh1} ~^ (r60 >> 13));
    r59[0:0] <= (((((r58[(c81[16:15] + 5)][1 +: 4] != 0) ? q95 : 8'hff) | 2'(u91.r27[(32'(unsigned'(y85)) % 100)].m0[3:3])) >= ({in0, u91.q44, 16'h0} < (c83[6:24] - q93[(c81[30:30] + 2)]))) && (((u91.r27[(32'(unsigned'(16'd64508)) % 100)].m1.lo >= q89.f3) ? ((8'h0 + pk::K0) ^ (14'h0 + 3'h4)) : 1'h0) != 0));
  end
  m1 #(.W(38)) u86 (
    .in0(q87),
    .clk(clk),
    .in1($signed(((^3'd5) ? pk::K0 : 11'h7ff))),
    .rst_n(rst_n),
    .in4('0),
    .in2(12'd0),
    .in3((((&32'd4169537272) ? c78 : in0) & (1'd1 ? 1'h0 : 8'd116))),
    .o0(q88),
    .o1(q89),
    .clk2(clk2),
    .oh(q90[38:7]));
  always_ff @(posedge clk) begin
    if ((&$unsigned(r59))) w80[2:0] <= {in0[5 +: 11], r60[7]};
    if ((|(in1 / (c72[3] | 48'd1)))) w80[31:30] <= ((10'h3ff - r61[(c78[9:7] + 5)]) >>> 5);
  end
  always_ff @(negedge clk2) begin
    w84.f3 <= (((^r61) ? r59[0:0] : 13'h1fff) | (-13'hd29));
  end
  assign o0 = ((in0[c83[21:24]] ? (14'(14'h700) inside {[14'd14521:14'd15711], 14'h3fff, 14'd14790}) : (8'(c83) !=? 8'b0?00000?)) >>> c78[2]);
  always_ff @(posedge clk) begin
    if ((^(9'h1c6 + 4'hb))) w84.f0[2] <= (|(&c81[((32'(unsigned'(c81)) % 18)) + 13 -: 14]));
  end
  assign q87 = '{(w84.f1 >>> 7), '{hi:11'h1f, lo:13'd2567}, (13'h1 + w84.f2.m1.hi)};
  assign q90[6:2] = 100'h1;
  assign w80[7:3] = (8'd255 ^ r61);
  always_ff @(posedge dclk) begin
    for (int i100 = 0; i100 < 4; i100++) begin
      r61 <= (|(64'h8000000000000000 - (r60[5] - r58[(i100 + 5)][(0) + 8 -: 9])));
      r61 <= {16'sd32768, {3{r61[5:7]}}};
      r61[5:9] <= (~&{(i100 < r60), (((^8'd22) ? r60[6][0:0] : r61[6]) ^ r58), $signed(r58[(i100 + 5)]), ((|i100) ? r61 : r60)});
    end
    if (((7'h40 ==? 7'b?1?0?01) >>> 5'(r60[((32'(unsigned'(r60[((32'(unsigned'(4'h1)) % 3) + 5)])) % 3) + 5)]))) begin
      r61[10:10] <= (((|r61) ? 12'hd87 : 8'h13) <<< 0);
      r61[12] <= (-r60);
      r61[6:11] <= (r61[12] ? (-r61) : (r58[(r61[9:10] + 5)] + r58[(r61[10:11] + 5)]));
    end
    r61[5:8] <= (11'd2047 ^ r61[(r61[5:7] + 5) +: 1]);
  end
  always_ff @(negedge clk2) begin
    if ((^$countones(r61[(w80[6:4] + 5)]))) w84.f0[4] <= ((in0[0:0] ~^ 24'd10712754) >= (15'd32437 ^ 1'd1));
  end
  assign y85 = 32'(w84.f0) ^ 32'(w84.f1) ^ 32'(w84.f2) ^ 32'(w84.f3);
  assign q90[39:39] = ((8'(8'(y85)) inside {8'h7b, [8'd57:8'd91], 8'b1????1?0}) + (r60[((32'(unsigned'(r59)) % 3) + 5)][1] ? 3'sh4 : w80));
  assign o1 = '0;
  always_ff @(posedge clk) begin
    if ((8'(c72[c81[25:24]]) !=? 8'b010110??)) w84.f0[0] <= ((c83 >= 14'sh3fff) == {r61[7:7], r60[((32'(unsigned'(r59[0])) % 3) + 5)], in0[w80[22:19]], c81});
    if ((c72[1][((32'(unsigned'(pk::K1)) % 3) + 2)].lo[14:1] !=? 14'b010?10?011010?)) w84.f0[3] <= r59;
    if ((&(c81 ^ c81[24:15]))) w84.f2 <= ((^8'h80) ? ((^r59) ? c81[10:10] : 10'h1d0) : (6'h20 * 7'h40));
  end
  assign q92 = '{'1, (15'h3620 & 15'h0), (16'hef31 < r60)};
  assign oh = 32'(r58) ^ 32'(^r59) ^ 32'(r60) ^ 32'(^r61) ^ 32'(c78) ^ 32'(w80) ^ 32'(c81) ^ 32'(c83) ^ 32'(y85) ^ 32'(q88) ^ 32'(q90) ^ 32'(q93) ^ 32'(^q95) ^ 32'(u91.q44);
  always_ff @(negedge clk) begin
    w84.f1 <= {{c78, in1.f1, r60[((32'(unsigned'(13'h1fff)) % 3) + 5)][1]}, ((^r60) ? 5'h1 : w80[4:1]), in0[r61[9:12]]};
  end
  always_comb begin
    c72 = '{16'hd217, 7'sh2, r59, pk::K1};
    casez (({5'h1, 8'd128, in1, r61} < (8'hc6 > r61)))
      1'b0, 1'b?: begin
        if ((&(r59 - c72[3][4].hi))) begin
          unique case (({5'd0, 13'sh1, 7'h40, 8'h1} < (pk::K1 ^ c72[r59[1:0]][4].lo)))
            1'd1: begin
              c72[in0[6:5]] = (pk::K1 / (c72[r61[7:8]] | 48'd1));
              c72[1][((32'(unsigned'(6'h20)) % 3) + 2)] = {(((r58[(r61[10:11] + 5)][3:2] + 15'h0) !=? 15'b11?00001?010?00) ^ ((r61[8] | 12'h5bd) ^ (c72[r61[9:10]][((32'(unsigned'(in1.f2)) % 3) + 2)] <= in0))), r58[(r59[1:0] + 5)][2:2], ((in1 * in0[1:0]) & {63'h1, 1'h1})};
            end
            1'd0: begin
              c72[r59[1:0]] = ($signed(pk::K0) ~^ (r59 * in1));
              c72 = '{((16'hffff ^ 32'h942d887e) ^ (r58[(in0[7:6] + 5)] * r58[(in0[5:4] + 5)])), ((r61[11:11] ? r60[((32'(unsigned'(pk::K2)) % 3) + 5)][in0[12:10]] : 1'h0) - (9'd494 ~^ 15'sh7fff)), (1'(r59) < (13'sh1000 & r59[in0[14:14]])), 129'((-r58))};
            end
          endcase
        end
      end
      1'b0: begin
        unique case (5'((63'(r61[11]) | {5{in0}})))
          5'd2: begin
            unique case (3'(r60))
              3'd7: begin
                c72[0] = (5'h1f - (~8'sh1));
                c72[3][((32'(unsigned'(2'h3)) % 3) + 2)] = '{hi:(16'h8000 & ((10'sd1 / (3'd1 | 3'd1)) >>> 2)), lo:{(r58[5][1 +: 4] * c72[r61[10:11]]), ((8'he9 + 1'h1) + (16'(c72[in0[4:3]][((32'(unsigned'(2'h3)) % 3) + 2)]) inside {16'h0, 16'b011?110??111?101, 16'b???1???01010??1?, 16'h6001})), (((15'd0 != 0) ? in0 : 10'h0) * (1'h1 + r61)), (r58 | 128'h325c730b75fd24b448a5fd5fad7ac826)}};
                c72[in0[8:7]][((32'(unsigned'(2'h2)) % 3) + 2)].lo = c72[in0[14:13]][((32'(unsigned'(((^r61[7:8]) ? r61 : r59[r59[0:0]]))) % 3) + 2)].hi;
              end
              3'd0, 3'd5, 3'd6: begin
                c72[r59[1:0]][((32'(unsigned'(r59)) % 3) + 2)] = ((~^r58) * (r61 <= r60));
                c72 = '{2'd3, r59, 4'd0, 9'he6};
              end
              3'd4: begin
                c72 = '{(r58[(r61[7:8] + 5)][(32'(unsigned'(r58[8])) % 7) +: 3] >>> 3), (~&1'd1), (r59 + r61[11]), {r58, 3'd4}};
              end
              3'd3: begin
                c72 = '{((10'd1021 % (r58[7][in0[15:14] +: 6] | 6'd1)) >= 32'(9'sh19b)), in1.f0[0:0], ({5{16'h0}} <<< 5'(r58)), {2'sh2, r61[(in0[6:4] + 5)], r58, (in0 * 9'd0)}};
                c72 = '{r60, 16'd1, 10'sd1, in0};
                c72[r61[10:11]][2] = '{hi:in1, lo:2'h2};
              end
            endcase
            if ((((r60[7][r61[5:7]] ? 1'h0 : r59) >>> c72[0][3].hi) != 0)) begin
              c72 = '{r61, $signed(6'h1d), ((r58[7] & 13'sh0) + (pk::K1 & in1.f1)), (8'(8'(((&15'sh53e8) ? r58 : r58[(in0[3:2] + 5)][(r59[1:1]) + 7 -: 8]))) inside {8'b1??010?0, 8'h89, 8'b0?0????1, [8'd88:8'd178]})};
            end else begin
              c72 = '{r59[1], r60, r61[6], r58[(r59[1:0] + 5)][(32'(unsigned'(in1.f2[0 +: 2])) % 9)]};
              c72[3] = {r60, in1, r59};
            end
            begin
              automatic logic [3:0][0:0] v73 = 4'hf;
              tk64(((24'd1 > r61) != {8'h0, in0}), (8'(8'd1) == 2'h2), ((r58[8] ^ 10'h290) | (32'd1 >>> in0[12:3])), v73);
              v73 = v73[r59[1:0]];
              c72 = '{(r61 == in1.f0[0:0]), (~^15'h7d93), ((&in0[12:1]) ? in0[0:0] : v73), (v73[r59[1:0]] * v73[in0[3:2]])};
              c72[2][((32'(unsigned'(v73[r59[1:0]])) % 3) + 2)] = ((~&v73[in0[8:7]]) / (in1 | 205'd1));
              c72[3][((32'(unsigned'(pk::K0)) % 3) + 2)] = '{hi:r60, lo:r60[6]};
            end
          end
          5'd27: begin
            c72 = '{{5{11'd2047}}, (^in0), 13'sh1, {in0[7:2], 3'sh1, r60[5], 14'd1}};
            case ((1'(8'd12) <<< 15'h0)) inside
              1'b0, 1'b?: begin
                c72[1] = (-8'sh2f);
              end
              1'b0: begin
                c72[0][((32'(unsigned'(r61)) % 3) + 2)] = '{hi:{r60[((32'(unsigned'(r58[7][(32'(unsigned'(9'hf1)) % 9)])) % 3) + 5)], (unsigned'(6'sh0) inside {[6'd62:6'd62], 6'h0}), ((8'h80 & 5'h0) & (9'h0 != 3'h7)), (|pk::K0)}, lo:16'h0};
              end
            endcase
          end
          5'd14, 5'd22: begin
            for (int i74 = 3; i74 >= 0; i74--) begin
              c72 = '{(|i74), $signed(i74), (!in0[r61[8:11]]), '1};
            end
            c72[in0[15:14]] = 3'h4;
            c72[r61[5:6]] = ((1'((~&(in1 ~^ in1.f0))) inside {1'h0, 1'd1, 1'h0}) & (|((2'h1 - 1'h0) ^ (r61 >> 1))));
          end
          5'd24, 5'd4, 5'd23: begin
            foreach (c72[i75]) begin
              c72[in0[14:13]] = {(r58[7][5:5] ^ i75), (r58[(in0[12:11] + 5)] + i75), 32'(r61), (~^i75)};
              c72 = '{(r61[(i75 + 5)] | i75), i75, {5{r61}}, '0};
            end
          end
          5'd21: begin
            casez (5'(72'({c72[0][4].lo, 4'd10, r61})))
              5'b110??: begin
                c72[r59[1:0]] = (fn65(r58) >= (4'd8 == 5'sh1f));
                c72[0] = (r61 >> 5'(pk::K1));
              end
              default: begin
                c72[3] = ((|(in1 * 1'sd1)) ? ((pk::K1 >> in1.f2) >= (7'sh46 | 7'sd64)) : (-(~in0)));
                c72[r59[1:0]] = ((16'(14'h0) * (-pk::K2)) & ((1'h1 ^ 127'h7fffffffffffffffffffffffffffffff) >= (11'h7ff - in0)));
              end
            endcase
            if (((8'(8'(c72[2])) inside {8'b?001??1?, 8'hff, 8'ha1, 8'd79}) + (pk::K0 << 2))) begin
              c72[r59[1:0]] = ((13'h1000 + c72[0]) + (~^r60[((32'(unsigned'(in0[((32'(unsigned'(r61)) % 14)) + 2 -: 3])) % 3) + 5)][in0[2:0]]));
            end else if ((^((r60 != 0) ? 11'd1996 : (r61 ~^ r60)))) begin
              c72[in0[1:0]][3] = '{hi:r61, lo:8'h1};
              c72[r59[1:0]] = (8'(r60[5]) inside {8'd128, 8'b00??1010, 8'd166, 8'd1});
              c72[r61[9:10]] = ((8'((((in1.f0 != 0) ? 11'd1024 : r58[6][0:0]) + (pk::K1 + in1))) ==? 8'b?00??11?) & 7'($signed(r59[0:0])));
            end
          end
          default: begin
            begin
              automatic logic [8:0] v76 = 9'h0;
              tk62((~|$unsigned(6'sh10)), r58, (r60[6] ~^ (r61[(in0[14:12] + 5)] % (5'hd | 5'd1))), v76);
              v76[(32'(unsigned'(c72[r61[11:12]])) % 9) +: 1] = ({4'h8, v76, pk::K1} ^ {5{r59}});
              c72 = '{r61[5:7], v76[0:0], v76, 12'hfc6};
            end
          end
        endcase
      end
      1'b1: begin
        if ((&(2'h1 + (r60 - r58[7][(32'(unsigned'(pk::K2)) % 9)])))) begin
          c72[in0[12:11]] = {((8'd247 << r59) >>> 5'(6'ha)), ((pk::K2 ==? 3'b010) - (in1.f0[r61[5:5] +: 1] != 12'hfff))};
        end else begin
          unique case (4'(((15'h7fff != 0) ? {in1, r61} : (6'h1 + in1.f0[0 +: 2]))))
            4'd4: begin
              c72 = '{(7'h69 - 13'sd2759), (2'h2 & r61[12]), in0[r61[6:9]], ((^r58[(r59[1:0] + 5)]) ? r59[0:0] : r60[7][in0[9:7]])};
              c72[in0[2:1]] = (5'((in1.f0 + r60)) - in0);
            end
            4'd13: begin
              c72 = '{(13'd8191 ^ 1'h1), (in1 * 3'h5), {5{r61}}, (64'he2ca9e7a56ac651e ^ r58)};
              c72[3][((32'(unsigned'(r59)) % 3) + 2)] = '{hi:(16'h0 ~^ 9'sha2), lo:(r59 <<< r58[(in0[15:14] + 5)][2])};
              c72[r59[1:0]] = (r61[6:12] + 13'd1);
            end
            default: begin
              c72 = '{((&{5{7'd0}}) ? {4{(r60 <= 1'h0)}} : r61[(in0[10:8] + 5)]), (5'd29 + {(r60[5][1:0] != in1), r58}), ((^(r58 <<< 5'(in1))) ? ((|r60) ? (11'h60d - 5'd16) : (r60[((32'(unsigned'(r59[1:1])) % 3) + 5)][2:2] - 14'h2dee)) : (16'({<<8{in0}}) | 1'd0)), {({4{in1.f0}} <= (5'h18 + 14'h1)), ((in1 + in0) >> 1)}};
            end
          endcase
          case (in0[12])
            1'd0, 1'd1: begin
              c72[r59[1:0]][((32'(unsigned'(17'd65536)) % 3) + 2)].lo[0:0] = (13'ha33 / (r59 | 2'd1));
              c72[1][3] = '{hi:(2'h0 - (((|r59[1:0]) ? r61 : 16'h8000) >= {1'h0, r61, r61[9 +: 1]})), lo:($signed(r60[((32'(unsigned'(r59)) % 3) + 5)][4:4]) - (c72[1] >> r61[8 +: 4]))};
            end
            default: begin
              c72 = '{32'sh80000000, {co71(r58, r58[(in0[9:8] + 5)][5:3], r60)}, ({{4{13'd0}}, {r61, r60[7][0:0]}, 14'd16383} + ((in0 != 0) ? (-14'd1623) : {17'h1fd17, 1'h0})), ((r59[1:1] ^ (r61 >>> 9)) << $signed(12'sh0))};
              c72[r59[1:0]][((32'(unsigned'(32'sd843919007)) % 3) + 2)] = 24'd8388608;
              c72 = '{13'h1000, '1, ((r58[5] != 0) ? (13'h531 !=? 13'b?0???10??0?1?) : (in0[in0[15:12]] << 5'(32'h1))), ({2{r59}} & (6'h3f == r60))};
            end
          endcase
          if ((^{2{(in1.f0[0] ? 8'h2 : c72[r59[1:0]][4])}})) begin
            c72 = '{in0[(32'(unsigned'(r60[((32'(unsigned'(in0[((32'(unsigned'(r60[((32'(unsigned'(r59[1:1])) % 3) + 5)])) % 10)) + 6 -: 7])) % 3) + 5)][1:1])) % 5) +: 12], pk::K2, r59[0:0], r60};
            c72[3][((32'(unsigned'(4'sd0)) % 3) + 2)].lo[0:0] = $onehot(17'((((&r59) ? r58[8][(0) + 2 -: 3] : 16'h1) == (9'd104 & c72[1]))));
            c72[r61[11:12]][4].lo |= 65'h37a757851723b196;
          end
        end
        c72 = '{((-(in0[14:10] ==? 5'b11?00)) <= (2'h3 - (2'h0 + r59[0:0]))), {200'(r58[(r61[6:7] + 5)][0]), $unsigned(in1.f2)}, (((6'h20 % (r61 | 8'd1)) >= {2{in0}}) - 6'sh3f), ((co71(12'h897, in1, in0) ^ {3{r59}}) >= (in0 * 8'(r58[(r61[11:12] + 5)][7:4])))};
      end
      1'b1: begin
        c72 = '{in1.f2, 13'd7377, 10'sd1, 7'h0};
        begin
          automatic logic [8:0] v77 = '0;
          tk62(r59, $clog2((r58 - r60)), ({1'h0, 3'h7} + (15'h4000 + 12'shfff)), v77);
          case (5'(32'(6'h3f)))
            5'd16, 5'd28: begin
              c72 = '{(6'h20 <= 2'd1), {v77, in0}, $signed(11'd131), (in0 - r59[0:0])};
            end
            default: begin
              c72[3][((32'(unsigned'(v77[((32'(unsigned'(v77)) % 9)) + 0 -: 1])) % 3) + 2)].lo[4 +: 9] = (1'(1'(r60)) inside {1'b1, [1'd0:1'd0], 1'b?});
            end
          endcase
        end
        c72 = '{$onehot0(pk::fn4(in0, pk::K1)), {10'h1, r58}, (({2{r59[in0[0:0] +: 1]}} - 7'h5e) >>> 0), ((^(in1 - r59[1])) ? ((31'hcc11c4c ^ 5'd0) + 11'h7ff) : 15'h0)};
      end
    endcase
  end
  always_comb begin
    c81 = ($signed(w80) - (r59 | 14'd7993));
    c81 = (15'sh5d6f != in1);
    for (int i82 = 0; i82 < 4; i82++) begin
      c81 = {(in1 << 82), ((&7'h13) || c81[0:0])};
      case (unsigned'(2'(($countones(r59) << r59[in0[14:14]]))))
        2'd0, 2'd1: begin
          c81[27:22] = in1.f0;
        end
        2'd3: begin
          if ((|(((^c81) ? c81[(32'(unsigned'(r61[5:5])) % 11) +: 21] : i82) % (c72[i82] | 48'd1)))) begin
            c81[i82] = ((i82 ^ 15'h0) >>> 5'(i82));
          end else if (((^c81[(32'(unsigned'(i82)) % 31)]) >>> 5'(8'h10))) begin
            c81[27:27] = $signed(((c78[i82 +: 10] != 0) ? in0[(32'(unsigned'(c72[i82])) % 11) +: 6] : r61));
            c81 = ((&c78) == (i82 & i82));
            c81[22:13] = ({$signed(i82), i82, c78[i82], in1.f2[(32'(unsigned'(c78[r61[8:11]])) % 3)]} <= ((11'h1f7 != 0) ? (c72[i82][((32'(unsigned'(r59)) % 3) + 2)].hi * i82) : (3'h2 >>> 2)));
          end else if (($signed({5{in0}}) != 0)) begin
            c81[27:25] = ((w80[i82 +: 4] >= i82) * (i82 < r61));
            c81[i82] = (({i82, i82, 15'h6a55} + (i82 + c78[c81[28:25]])) ^ {c78[i82], i82});
            c81[(32'(unsigned'(in0[(i82) + 0 -: 1])) % 12) +: 20] ^= ((5'h0 | r60[6]) % (16'(r59) | 16'd1));
          end else begin
            c81[i82 +: 11] = (72'(r60) - (r61 < i82));
          end
          c81 = (-r60[5]);
          c81[i82] = (~(i82 | c78));
        end
        2'd2: begin
          case (5'(32'({i82, c72[i82][((32'(unsigned'(pk::K0)) % 3) + 2)]}))) inside
            5'b??011, 5'b01?11: begin
              c81 = 5'({3{i82}});
              c81[(32'(unsigned'(c72[i82][((32'(unsigned'(in1)) % 3) + 2)].lo)) % 25) +: 7] = 8'(r61);
            end
            5'b???11: begin
              c81 = $clog2(($signed(i82) << 28));
            end
            5'b00???: begin
              c81 = r60[5];
              c81[30:11] = ((c72[i82] != in1.f2[2:0]) == (c81 & r58));
              c81 = ($onehot(in0[((32'(unsigned'(w80)) % 13)) + 3 -: 4]) ? ((i82 != 0) ? ((i82 - r59[r61[6:6]]) - (^i82)) : ((i82 - c72[1][4]) <= {4{i82}})) : ((&(c78 * i82)) ? ($countones(c78[10:2]) - $unsigned(2'h2)) : (((^i82) ? i82 : c81[i82]) - i82)));
            end
            default: begin
              c81 = (((in1 ^ r58) | (8'sd2 >>> 5'(r60))) + (((32'd1255575016 != 0) ? i82 : r61) ^ {3{i82}}));
              c81 = i82;
              c81[i82 +: 17] = {i82, (~&c78[4:1])};
            end
          endcase
          c81 += {i82, r61[(i82) + 6 -: 2], (pk::K2 >>> 2), (i82 + c78)};
        end
      endcase
    end
  end
  always_ff @(posedge clk) begin
    w80[8] <= (((|r59) ? c78 : c72[c78[6:5]][((32'(unsigned'(r60[6])) % 3) + 2)]) | $unsigned(r60[((32'(unsigned'(in1)) % 3) + 5)][2:1]));
  end
  always_ff @(posedge dclk) begin
    r58 <= ((1'((1'd0 * r58[(r61[9:10] + 5)][(32'(unsigned'(r60[5])) % 9)])) inside {1'b?, [1'd1:1'd1]}) <= (8'(8'((r58 >>> 4'h1))) inside {8'd58, [8'd44:8'd142], [8'd70:8'd198]}));
    if ((~&$signed(r58))) begin
      r58[(r61[8:9] + 5)][(32'(unsigned'(r61[(3) + 7 -: 3])) % 7) +: 3] <= ((r58 / (r58 | 36'd1)) <= (12'sh0 ^ r60[((32'(unsigned'(4'd8)) % 3) + 5)]));
      if ((&{$signed(r61[6]), r61, 1'h1, (pk::K0 & r60)})) begin
        case (1'({{7'h0, pk::K0}, (r60 ~^ 7'h16), 3'h7}))
          1'd0: begin
            r58[5] <= (17'(r60[5][4:0]) & 16'(11'd242));
          end
          1'd1: begin
            r58 <= ((~&((~^r61) - (1'h0 ? 7'sd19 : 1'd1))) | (&((&pk::K1) ? (~^r60) : (^r60[((32'(unsigned'(5'h1)) % 3) + 5)][r61[9:11]]))));
          end
          default: begin
            r58[(r61[10:11] + 5)] <= r58;
            r58[(r61[10:11] + 5)][0 +: 9] <= (((^r58) ? (r60 + 3'h4) : (1'd1 ^ 3'd4)) + 14'd8192);
            r58 <= (3'h0 ^ 3'h1);
          end
        endcase
        foreach (r58[i98]) begin
          r58[((i98 - 5) + 5)] <= r60[5][6:3];
        end
        r58[(r61[6:7] + 5)] <= ({4{r58[5]}} + (15'sh1 | 1'd0));
      end else begin
        r58 <= (6'({<<3{6'h1}}) | 1'd0);
        r58 <= $signed({r58, r61, r58[(r61[7:8] + 5)], r61});
        r58[(r61[9:10] + 5)] <= '1;
      end
      if ((^{3{$signed(r58)}})) begin
        if (({r58, 31'h7fffffff, 4'sh8} != {3{1'sh1}})) begin
          r58[8] <= {5{((&r61[7:12]) ? r58[(r61[8:9] + 5)][(32'(unsigned'(11'h0)) % 9)] : r60)}};
        end else begin
          r58[(r61[10:11] + 5)] <= ((1'((8'(31'(r61[9:12])) !=? 8'b0?11?00?)) inside {1'b?, 1'b?}) * (|((8'sh0 ^ 3'h1) == (2'h2 - 12'h0))));
          r58 <= {((((|r60[7][2:0]) ? r60[((32'(unsigned'(11'd0)) % 3) + 5)][6:1] : r61[(r61[10:12] + 5)]) - {r58[(r61[10:11] + 5)][0 +: 9], 15'h4000, r58[(r61[7:8] + 5)][r61[8:9] +: 6]}) ^ $signed((r58 + r61))), 127'(((&12'd0) ? 4'h0 : r60))};
          r58[6][3] <= (!65'(16'd65535));
        end
        for (int i99 = 0; i99 < 4; i99++) begin
          r58[(r61[11:12] + 5)] <= i99;
          r58 <= pk::fn4({2{i99}}, (r60[((32'(unsigned'(i99)) % 3) + 5)][((32'(unsigned'(i99)) % 7)) + 1 -: 2] | 3'h0));
          r58 <= (r58 > 7'd0);
        end
      end
    end
  end
  assign o2 = ((|{6'h5, 3'h4, u91.r27[(32'(unsigned'(16'h1)) % 100)].m0[14], 8'h80}) ? ((9'h1ff & 11'h1d8) - (pk::K1 + 8'h5)) : ((pk::K0 ? q95 : q94.f0) / ((q94.f3 / (q90[14:5] | 10'd1)) | 10'd1)));
  assign w80[29:13] = (1'(((^r58) && (|c72[in0[7:6]]))) inside {1'b1});
  assign w84.f0[1] = ((r60 != 0) ? 14'h2000 : (in1.f0 | 13'd0));
  for (genvar g96 = 0; g96 < 3; g96++) begin : gb97
    always_ff @(negedge clk)
      if ((|co71(q93, q93, '0))) r60[(g96 + 5)] <= w80;
  end
  assign w80[12:9] = ((9'h1ff + c78) % ({9'h78, 3'h0} | 12'd1));
  m1 #(.W(41)) u91 (
    .in0(q92),
    .clk2(clk2),
    .o1(q94),
    .in4('0),
    .o0(q93),
    .oh(q95),
    .clk(clk),
    .rst_n(rst_n),
    .in2((r61[6:6] ? (pk::K1 ~^ r59[c78[6:6] +: 1]) : 13'h1fff)),
    .in3(($clog2(15'd1) ^ (|c81[12:9]))),
    .in1((1'(11'h51b) + (6'h3d + 11'h7ff))));
  assign o3 = (~^((^16'h0) ? (^9'd0) : (u91.r25[15] * q89.f2.m3)));
endmodule
module t;
  logic clk = 0, rst_n = 1, clk2 = 0;
  int cyc = 0;
  localparam int W = 16;
  logic [63:0] s0 = 64'hcf7bdaaac5a5bce1, s1 = 64'hab3bf30973c408fa;
  function automatic logic [63:0] nx(input logic [63:0] v);
    v ^= v << 13; v ^= v >> 7; v ^= v << 17; return v;
  endfunction
  logic [W-1:0] in0 = 8'd88;
  s0_t in1 = 205'h992e8cabd659562d3909d304f2fb3f4aecb64f78c70a79f6339;
  logic [11:0] o0;
  logic [2:0][7:0] o1;
  logic o2;
  logic signed [3:0] o3;
  logic [31:0] oh;
  dut dut(.clk(clk), .rst_n(rst_n), .clk2(clk2), .in0(in0), .in1(in1), .o0(o0), .o1(o1), .o2(o2), .o3(o3), .oh(oh));
  always @(posedge clk) begin
    s0 <= nx(s0); s1 <= nx(s1 + 64'd1); cyc <= cyc + 1;
    in0 <= 16'(s0 >> 1);
    if (s1[10 +: 2] == 0) in1 <= 205'({s0 >> 10 , s1 >> 21 , s0 >> 9 , s1 >> 20});
  end
  initial begin #2; forever #13 clk2 = ~clk2; end
  initial begin
    for (int k = 0; k < 60; k++) begin
      #5 clk = 1; #2 rst_n = (k % 23) != 3;
      #1 $display("%0d %h %h %h %h %h", cyc, {o0}, {o1}, {o2}, {o3}, {oh}); #2 clk = 0;
      #3 $display("%0d %h %h %h %h %h", cyc, {o0}, {o1}, {o2}, {o3}, {oh});
    end
    $finish;
  end
endmodule
