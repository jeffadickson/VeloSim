// random design, seed 88300009
typedef enum logic [2:0] {E0_0 = 3'h0, E0_1 = 3'h4} e0_t;
typedef struct packed {logic [1:0][7:0] f0; e0_t f1;} s0_t;
import "DPI-C" function int c_mix(input int a0, input int a1);
import "DPI-C" function byte c_byte(input byte a0);
import "DPI-C" function shortint c_short(input shortint a0, input byte unsigned a1);
import "DPI-C" pure function longint c_long(input longint a0, input int a1);
import "DPI-C" pure function bit c_parity(input bit [69:0] a0);
import "DPI-C" function void c_next(input bit [99:0] a0, output bit [99:0] z);
import "DPI-C" function void c_not(input logic [39:0] a0, output logic [39:0] z);
import "DPI-C" function int c_text(input string a);
import "DPI-C" function void c_reverse(input int a[], output int z[]);
interface p_m0 #(parameter int W = 8);
  s0_t in0;
  int in1;
  logic [3:0] o0;
  s0_t o1;
  s0_t o2;
  logic [31:0] oh;
  modport mp(input in0, input in1, output o0, output o1, output o2, output oh);
endinterface
module m0 #(parameter int W = 8, parameter logic [7:0] M0 = 8'b0??01?1?) (input logic clk, input logic rst_n, input logic clk2,
  p_m0.mp p);
  e0_t [2:0] r1 = 9'h6a;
  s0_t r2 = '0;
  e0_t r3 = E0_0;
  logic [199:0] r4 = '0;
  logic [95:0] r5 = '0;
  e0_t [1:0] r6 [16] = '{default:'0};
  e0_t [1:0] z7 = '0;
  logic [6:2] z8 = 5'h1f;
  s0_t z9 = '0;
  logic dclk = 0;
  logic [1:0] dcnt = 0;
  s0_t w20 = 19'd262144;
  s0_t c21;
  e0_t [3:0] c22;
  e0_t [4:0] c23;
  logic gen_l = 0;
  wire gclk;
  function automatic int tk10(input s0_t a0, input logic [0:6] a1, inout logic [15:0] z);
    z = a0.f1;
    if (((12'd1498 > a0) || (|(7'h57 - 10'h1)))) begin
      if ((({9'h0, 4'sd0, a1[3:3], 10'd653} + (z[14:1] >>> 5'(14'hebd))) != 0)) begin
        z[8:0] = 17'h18faf;
        z = ((3'h6 | 40'hffffffffff) <<< 5'(z));
      end else begin
        z = ((-((32'hffffffff ~^ 12'h800) != (5'h0 & 6'h25))) ~^ ((11'd1024 > 8'sd94) ? $signed((12'd2048 + 2'sh0)) : ({16'd4471, 9'h97, z[6:0]} | 7'(a1 ** 1))));
      end
      if ((&13'h0)) begin
        z = (((|z) ? 11'd1 : ((a0 != 0) ? 9'h1ff : 7'h40)) > ($unsigned(12'd3227) ==? 12'b?1??1100???0));
        z[4 +: 3] = (((5'd25 ^ a0.f1) != a1[3]) ^ ((7'h40 <<< 6) / ((z == z) | 1'd1)));
        z[15:0] = {12'd845, (15'h4000 & 6'h3f), 127'((2'd2 / (8'd255 | 8'd1)))};
      end else if (((11'h3cf > z) >>> 2)) begin
        z[(32'(unsigned'(11'd1)) % 16)] = (2'd3 <= 5'd5);
        z[12:9] = ((|16'({8'sh4a, z[(32'(unsigned'(a1[0 +: 6])) % 9) +: 8]})) ? ((~|$signed(200'sh0)) ~^ ((a1 + 2'h2) - 6'h20)) : (((z - 3'h7) | (a1[(32'(unsigned'(12'h0)) % 7)] ? 8'sh0 : 7'd85)) % (((z[1:1] < a1[(32'(unsigned'(10'h3ff)) % 7)]) != a1[2]) | 1'd1)));
      end else begin
        z = (15'd32767 >= a1);
        z = ((((^a0.f1) || (9'h0 != 0)) & (a1 != a1[3])) - ((z ^ a0) < 32'(10'h1)));
      end
      z[8:8] = a1;
    end
    return 1;
  endfunction
  function automatic int tk11(input logic a0, input s0_t a1, input s0_t a2, output int z);
    z = 66'(13'd8119);
    z = ((&(13'h1 + z)) ? (8'(8'({13'd1, 12'shb19, a1.f1})) inside {8'd255, 8'b1??1????, 8'b?1????1?, 8'd1}) : ((16'h8000 >> 6) | 1'h1));
    case (2'((12'(9'h1ff) ^ $unsigned(12'hfda)))) inside
      2'b11: begin
        if ((^{a2, 32'h1, (11'sh1 <<< 10), ((9'sd1 != 0) ? 1'h0 : 10'h200)})) begin
          z = (((&66'h0) ? (7'(7'd105) inside {7'b??10000, 7'd46, 7'd113, 7'h7}) : (1'h1 ^ 11'h5ea)) % (1'h0 | 1'd1));
          z = ((a2 != 0) ? (7'sh25 - 2'h3) : 100'hdaf5d38acc40d4158aa0fdce4);
          z = ((3'sh7 != 32'd1) > 15'd6009);
        end else if ((|(8'd97 >>> 5'(127'h40000000000000000000000000000000)))) begin
          z = {1'd0, ((11'h233 != 0) ? (unsigned'(12'shad4) inside {12'b0011?0?0??1?}) : (~a2.f0))};
          z = ($signed(2'h1) * (((&12'h6d1) ? 8'd255 : 5'h10) ~^ (14'h3a24 + 13'h0)));
          z = ((^((&6'h3f) ? a0 : 2'h1)) ? ((a0 * 8'hff) == {5'h10, 17'h13fce, 1'sd1, a2.f1}) : (z ^ ((^63'h4000000000000000) ? 16'h98fc : 1'h0)));
        end
      end
    endcase
    return 1;
  endfunction
  function automatic logic [16:0] fn12(input s0_t a0, input s0_t a1, input logic [8:0] a2);
    logic [16:0] res = {a1, (13'sd8191 - 1'h0), a2};
    if ((^{res, 11'sh1, 4'h0})) begin
      if ((|((~^6'h1) * (5'd6 | 8'd1)))) begin
        res = {5{(((^a1) ? 7'h7f : 6'h1) >>> 7)}};
      end else if ((((1'h1 + a0) - $signed(64'h591d0d2c7891dc97)) != 0)) begin
        res = (((|(10'h1 & a1.f1)) || (^(a2[1 +: 7] + 1'h1))) ? (((&3'h2) ? {12'shfc9, 8'h1} : $unsigned(9'd412)) - (8'((8'd142 | a1.f0[0])) inside {[8'd160:8'd182], [8'd64:8'd74], 8'h1})) : 1'h0);
        res = 31'({(a2 - 1'h1), a0, 16'hffff});
        res = ((((6'sd63 <= 32'shc984d9f0) ^ (11'h156 % (a1 | 19'd1))) <= {(8'(8'h80) inside {8'h0, 8'h1, 8'b??01??0?}), (5'h1f & a1.f0[(32'(unsigned'(14'h0)) % 2)][(32'(unsigned'(a1.f1)) % 3) +: 6]), (12'd4095 ^ 7'd127), 128'(9'h1b1)}) << 1);
      end
      res |= 8'h0;
      res = a2[1:1];
    end else begin
      if ((&((15'h4000 != 0) ? $onehot0(4'd1) : (66'h64deabdd8912af01 + a1)))) begin
        res[11 +: 6] = ((^8'd0) ? (((12'h69a + 15'h0) >>> 3'h3) ~^ $unsigned(a1.f0[1][1])) : ((9'(9'hb4) inside {9'b?0001?1??, 9'h1, 9'd459, 9'd185}) !=? 1'b?));
      end
    end
    if ((((&3'sd0) ? $signed(a2) : {14'sd0, a2[4:2], 8'd128}) != 0)) begin
      begin
        automatic int i13 = 0;
        while (i13 < 17) begin
          res = 10'h36a;
          res[6:6] = 72'hf1a7f27a57cbb4c4a5;
          res[(32'(unsigned'(1'h1)) % 12) +: 6] = {((72'h9b5593a039fa37dba9 + 1'h1) < $signed(a0.f0[(32'(unsigned'(res)) % 2)][(32'(unsigned'(12'd2014)) % 7) +: 2])), ((9'd165 + 2'h1) != (3'h3 - 13'h70b))};
          i13++;
        end
      end
      casez (1'(129'(13'h0)))
        1'b?, 1'b1: begin
          res = ((|(32'd1937127689 ~^ 5'h1a)) + {4{(9'h1 >= 31'h40000000)}});
          res[(32'(unsigned'(a1)) % 9) +: 9] -= ((~14'h1) <= $signed(12'h0));
        end
        1'b1, 1'b1: begin
          res = 24'h1;
        end
        default: begin
          res = {12'd2048, 11'sh46c, 1'h1, a0.f0[0][5:4]};
          res[1:0] = {5'h1f, (a0.f0 - a0.f1), 16'd65535, 8'h0};
          res[4:4] = (a1.f1 >>> 1);
        end
      endcase
      res[10:1] = $signed((7'd35 ~^ ((~|3'd1) <= {9'h1, 13'h0})));
    end else if ((&((63'h27c8fbe8b93e4549 ^ 7'd64) + (1'd1 | 6'h10)))) begin
      case ((~|{2{12'h37f}})) inside
        1'b?, 1'b?: begin
          res[8:1] ^= 16'((&res));
          res[16:10] = {3{$countones(((15'sh7fff & res) / ((14'h24b1 << 5'(24'd6418397)) | 14'd1)))}};
        end
        1'b0: begin
          res = (8'(160'h9bbe9215afe4caca2046cb3d0b8280bfe4f423ce) ==? 8'b1001???1);
          res[0:0] = {5{{12'sd2048, ((~^6'sh2a) | (a2[(32'(unsigned'(1'h1)) % 9) +: 1] - 7'h1))}}};
          res = (2'h1 << 2);
        end
        1'b1, 1'b?: begin
          res[(32'(unsigned'(a2[0 +: 9])) % 11) +: 7] = ((((|a1) ? 14'sd0 : res[6:2]) + (40'sh308f2c9e52 == a0)) + $clog2((4'd10 & (12'hd37 ~^ 160'sh8a5eeb17ad4afc493be1a51cb3d7fec56eacaf3f))));
          res = ((((32'h1 | 24'h1) / ((res != 2'h0) | 1'd1)) * 8'((10'd902 + a0.f0))) & ({a2[3:0], (129'h100000000000000000000000000000000 != 128'h4a997eb4590e9037219eb78e2aa20716), 2'h2} ^ 160'h61411d4f6e3a6f5f3a085fa231e186b36c01f66b));
        end
        1'b?, 1'b1: begin
          res[2:2] = {a0.f1, 15'h4000};
        end
        1'b?, 1'b0: begin
          res = {((res[(32'(unsigned'(a1)) % 8) +: 10] + a2[8:5]) & (2'h3 <<< 2)), ((^16'hffff) ? a0 : a0.f1)};
          res = (-((3'h0 > 1'sh1) + {3{3'h6}}));
        end
        default: begin
          res[6:3] = (13'h1000 == 32'd2785866475);
          res[16:1] = (4'(8'd128) | 5'sh13);
          res[1:0] += ((^13'h169) ? (a0.f0 << 5'(a0)) : (^2'h1));
        end
      endcase
      res = '1;
      res[9:0] = (a2[((32'(unsigned'(11'd2047)) % 2)) + 7 -: 8] - 4'd15);
    end else if ((&((2'h2 !=? 2'b11) | {16'd47400, 33'h9c359651, 13'sd1426}))) begin
      begin
        automatic int i14 = 0;
        repeat (17) begin
          res[i14] = '1;
          i14++;
        end
      end
      if (((a2[5:4] >>> 5'(a1.f0[(32'(unsigned'(a2)) % 2)])) < (res >= 8'shff))) begin
        res[1 +: 14] = (32'h82c9b8ef >> 1'sd0);
        res[12:12] = ((2'd0 << 5'(66'h30dd10204504090f5)) >= a1);
      end else if ((^(11'h48b ^ (a1 >= 9'h0)))) begin
        res[10 +: 5] = (96'(8'h80) + 14'h1);
        res[(32'(unsigned'(3'd6)) % 4) +: 14] = 4'd13;
      end
    end else begin
      for (int i15 = 16; i15 >= 0; i15--) begin
        res[4:1] = {a0.f0[(32'(unsigned'(5'h0)) % 2)], a1.f0, 15'sd32767, 1'h1};
        res = {{32'(9'd0), ((13'hab5 | 16'hc957) < (14'sh1 << 5'(15'd18891))), a1.f0[(32'(unsigned'(10'h1)) % 2)][(32'(unsigned'(a1.f1)) % 8)], (1'd1 ? (129'hb79fc3bd224ebd1b7076c69deda448e7 != 16'hffff) : 8'(8'd87))}, 11'h400, 11'h6a2, (((3'(3'd7) inside {[3'd3:3'd3], 3'b00?, 3'h1}) == (i15 * a2)) & ((2'h2 <= 2'sd3) ~^ ((^13'h1fff) ? res : 8'd128)))};
        res = ((31'h17d8c6da ~^ 7'h5) + i15);
      end
      if ((72'((-2'd3)) != 0)) begin
        res[(32'(unsigned'(5'h1)) % 17)] = ((32'hffffffff + 1'h1) > 65'h1f81fbc1f8e823661);
      end
      for (int i16 = 0; i16 < 3; i16++) begin
        res = (a0 + 2'd3);
        if ((|((&i16) ? 10'd307 : 16'd0))) continue;
      end
    end
    for (int i17 = 0; i17 < 4; i17++) begin
      res = {a1.f0, {a0.f1, (3'd1 | 14'd595), (a1 ~^ 8'hff)}};
      res = ((a1 >= (a1 ^ 8'h93)) >> ((&16'h8000) ? 6'd32 : 11'h7ff));
      res[i17] = (7'(a1) + 16'((5'(14'd1) >> 5)));
    end
    if ((|(8'sh80 << 5'(7'd5)))) return 8'h98;
    return res;
  endfunction
  function automatic s0_t fn18(input e0_t [3:0] a0, input s0_t a1, input e0_t [2:0] a2);
    s0_t res = ({2{a2[2]}} ~^ {p.in0.f0, p.in0, p.in0.f1});
    res.f0 = (((&(-96'h15b4d75746166d2259a70405)) <= (~((p.in0 != 0) ? p.in0 : p.in0))) ~^ {p.in0, ((p.in0.f0 >>> 17) > {5{res.f0[(32'(unsigned'(p.in0.f0)) % 2)][3]}})});
    for (int i19 = 0; i19 < 3; i19++) begin
      case (4'({5{(p.in0 >>> 5'(127'h40000000000000000000000000000000))}})) inside
        4'b10?0, 4'b111?: begin
          res = (({p.in0.f0[(32'(unsigned'(a1.f1)) % 2)], p.in0.f0[(32'(unsigned'(p.in0.f1)) % 2)][0 +: 8], a2[i19], p.in0.f1} <= (a0[i19] ^ res.f0)) ? $signed(((^a1.f0[(32'(unsigned'(p.in0)) % 2)]) ? a1.f1 : (p.in0.f0[(32'(unsigned'(p.in0)) % 2)] >> 5'(16'h0)))) : p.in0);
          res.f0 = ((p.in0 != 0) ? res.f0 : p.in0);
          res = (2'd0 ^ ((8'(a1.f0[(32'(unsigned'(p.in0)) % 2)]) inside {[8'd85:8'd178], 8'd128, [8'd192:8'd192]}) ^ (a2[i19] >= res.f1)));
        end
        4'b1100, 4'b0110: begin
          res.f1 = e0_t'(3'((p.in0 ~^ p.in0.f0[(32'(unsigned'(p.in0.f0)) % 2)])));
          res.f1 = E0_0;
          res = (((p.in0.f1 + p.in0.f0[0]) << 6) ~^ 10'h1);
        end
        4'b0??1, 4'b1000: begin
          res.f1 = e0_t'(3'(((a1 / (i19 | 32'sd1)) % ((res.f0[(32'(unsigned'(p.in0)) % 2)][(32'(unsigned'(p.in0)) % 8)] <= a2[i19]) | 1'd1))));
          res = '{f0:(p.in0.f0[(32'(unsigned'(p.in0)) % 2)] > res.f1), f1:e0_t'(3'(((res <<< 7) <= (p.in0 * p.in0.f0))))};
        end
        4'b?01?: begin
          res.f1 = e0_t'(3'(({2{(p.in0.f1 / (p.in0.f0 | 16'd1))}} + (&63'(200'h9e2d97d9a1ec890a6b3be672f240f661c5ecc7cae86f10c230)))));
          res.f0 = 40'h8000000000;
        end
        default: begin
          res = '{f0:(((&p.in0.f1) ? p.in0 : p.in0) * (p.in0.f1 - p.in0.f0)), f1:e0_t'(3'(({p.in0.f0[(32'(unsigned'(1'd1)) % 2)], p.in0.f0} == (p.in0.f1 ~^ p.in0.f1))))};
          res = ((11'h6a6 ^ p.in0) >= (&res.f0));
        end
      endcase
      res.f1 = e0_t'(3'((100'(p.in0.f1) ^ 24'(3'd3))));
      if (((a1 ^ p.in0.f1) != 0)) break;
    end
    return res;
  endfunction
  function automatic void do24();
    c21 = '{f0:(z8 >>> 2), f1:e0_t'(3'((z7[z8[2:2]] - 72'hc5003764eaf141d2f5)))};
    c22 = r6[z8[6:3]];
    c23 = ((3'h7 - 16'd0) + r6[z8[5:2]][1]);
    c22[z8[4:3]] = r3;
  endfunction
  task automatic do28();
    r2.f0 <= ({3{$signed((z7 * 4'hd))}} + ((!(1'h1 & 8'ha5)) - ((z8 + 5'h1f) ^ (-c21.f0[1][r5[55:53]]))));
    if ((^((r4[(32'(unsigned'(72'h0)) % 164) +: 37] << 5'(7'd0)) << 3))) begin
      r2.f1 <= e0_t'(3'(((^((&w20) ? 13'd4096 : 40'(7'sh0))) ? $signed(c23[3]) : (((3'(c23[(32'(unsigned'(w20)) % 5)]) inside {3'h6}) << c22[0]) == c22))));
      r2.f1 <= r3;
    end else if (((fn18(z8, '{f0:z8[(r5[20:19] + 2) +: 2], f1:r3}, 9'h150) ~^ (4'd15 - 5'h8)) != 0)) begin
      r2 <= '{f0:'0, f1:e0_t'(3'((z9.f0 <= 1'd1)))};
      r2.f1 <= E0_0;
    end else begin
      for (int i25 = 2; i25 >= 0; i25--) begin
        r2.f0 <= ($unsigned((r1[i25] >>> c22[r5[65:64]])) <= (((&p.in0) ? c23 : r5) - (8'sd252 != r1[(32'(unsigned'(c23[i25])) % 3)])));
        r2 <= '{f0:15'h1, f1:E0_0};
        r2 <= ((r5[67:16] % (i25 | 32'sd1)) & (c23[(32'(unsigned'(i25)) % 5)] ~^ c23[(32'(unsigned'(i25)) % 5)]));
      end
      r2 <= '{f0:(($clog2(5'h0) | (16'h1 - 127'h0)) | ((c21.f1 - c23) - (z8 ==? 5'b101?1))), f1:r3};
    end
    r2.f1 <= e0_t'(3'({{4{(1'h0 ^ w20.f0[z8[4:4]][6:2])}}, 2'd0, ((^z7) ? (^z9) : (6'sd1 < z7[r5[26:26]])), ((~72'h694ddcc7120d91cc0e) >>> 39)}));
    if ((^24'h786cd8)) begin
      r2.f1 <= e0_t'(3'((-(8'd90 / (64'h8000000000000000 | 64'd1)))));
      case (3'(((200'h1 - r2.f1) ^ {z9.f0, w20, 16'hb6b4, w20.f0[1]})))
        3'd0, 3'd7: begin
          r2 <= ($unsigned(z8[((32'(unsigned'((r2.f0[1] ^ r2))) % 5) + 2)]) !=? 1'b1);
          r2.f1 <= r3;
          r2.f0 <= 4'h9;
        end
        3'd3: begin
          r2 <= (c21 - c22);
          r2.f0 <= {5{(!7'h7f)}};
        end
        3'd1: begin
          r2.f0 <= (&12'((z8[4:4] ? 16'(z7[r4[31:31]]) : (r4[(32'(unsigned'(12'h1)) % 200)] ~^ 32'h80000000))));
          r2.f0 <= $signed(z8);
          r2.f0[r5[59:59]][0 +: 8] <= r2.f1;
        end
        3'd5: begin
          r2.f1 <= r3;
          r2.f0 <= 15'h0;
          r2.f0 <= ((p.in1 ^ z8) >> 5'(8'h0));
        end
        default: begin
          r2.f0[r5[87:87]][4] <= (10'd607 == r4[(32'(unsigned'(c22[z8[3:2]])) % 200)]);
          r2 <= {13'h18c4, z9, 3'd6};
          r2 <= '{f0:r1, f1:r3};
        end
      endcase
      begin
        automatic int v26 = 32'sh1;
        void'(tk11(1'h1, (8'(8'((r5 >>> 2'h2))) inside {8'b0?01?1?1}), {4{$signed(16'd0)}}, v26));
        r2.f1 <= e0_t'(3'((1'(p.in1) ? c_mix(r5, 72'hffffffffffffffffff) : (c_short(r4, r4) - (r3 <= z7[0])))));
        r2.f0[r4[86:86]] <= (r2.f0 ^ v26);
        r2 <= ((((p.in1 <<< 15) < {13'd4096, z9}) == ((66'sh0 | r3) <= (c22 | z8))) & v26);
      end
    end else if ((p.in0.f0[r4[196:196]][3:1] < z7)) begin
      r2.f1 <= e0_t'(3'((&16'sh1)));
      for (int i27 = 2; i27 >= 0; i27--) begin
        r2 <= (z8 * i27);
      end
      if ((((5'd1 >> 3) << z8[5:4]) != 0)) begin
        r2.f0 <= ((^9'h1ff) ? c21 : 11'h3a1);
      end
    end
  endtask
  task automatic do38();
    r3 <= E0_0;
    r3 <= r3;
  endtask
  s0_t kv49 = '0;
  s0_t kv50 = '{f0:16'd0, f1:e0_t'(3'h1)};
  logic [8:0] kv51 = '0;
  localparam logic [16:0] K48 = fn12('0, '{f0:16'd0, f1:e0_t'(3'h1)}, '0);
  initial #1 if (K48 !== fn12(kv49, kv50, kv51)) $display("CONST %m.K48");
  s0_t kv53 = '{f0:16'had67, f1:E0_0};
  s0_t kv54 = '{f0:16'heee9, f1:E0_1};
  logic [8:0] kv55 = '0;
  localparam logic [16:0] K52 = fn12('{f0:16'had67, f1:E0_0}, '{f0:16'heee9, f1:E0_1}, '0);
  initial #1 if (K52 !== fn12(kv53, kv54, kv55)) $display("CONST %m.K52");
  initial begin : pr47
    static s0_t v45 = '0, v46 = 19'd340543;
    forever begin
      @(posedge clk);
      fork
        begin #4; v45 = '{f0:(1'd1 * 32'h0), f1:e0_t'(3'((c21.f0[r4[35:35]][0:0] >= 16'h0)))}; end
        begin @(negedge clk); v46 = '0; end
      join
      z9 <= (32'(z7[r5[95:95]]) - {c23, c23, w20, c21.f1});
    end
  end
  always_ff @(posedge dclk) begin
    do38();
  end
  assign gclk = clk & gen_l;
  assign p.o2 = ((72'(w20) <= c21) + ((15'd1 > 1'h0) > (r1 >= 4'hf)));
  always @(posedge clk) if (!((64'hc9d5ea1ffa64def6 != 0))) begin
    w20.f0 <= (1'h1 * r1);
  end
  initial begin : pr41
    static e0_t [1:0] v39 = 6'h20, v40 = '0;
    static int n = 0;
    forever begin
      n = 0;
      do begin @(posedge clk); n++; end while (n < 5 && !((14'(14'd12721) inside {[14'd2042:14'd5983], 14'h2000, 14'b010010??1011??})));
      z7 <= ((r3 * 5'd31) < (r2 - w20.f1));
    end
  end
  always_ff @(posedge clk) begin
    dcnt <= dcnt + 1;
    dclk <= dcnt[1];
  end
  always_ff @(negedge clk) begin
    if ((11'h400 !=? 11'b1??1??01??1)) begin
      r4[49 +: 3] <= $unsigned(z8);
      r4[47 +: 19] <= (9'd409 ^ (((14'h1b21 != 0) || 1'h0) - (c21.f0 / (r2.f0[r5[20:20]] | 8'd1))));
      r4 <= ((p.in1 != 0) ? c22[z8[5:4]] : z8[3:2]);
    end
    if (((w20.f0 <<< 17) != 0)) begin
      r4[130:86] <= (((|w20.f0) * (~&12'h5ad)) - 100'((11'h774 + z8[((32'(unsigned'(11'h18d)) % 5) + 2) +: 1])));
      r4[(32'(unsigned'(r5)) % 176) +: 25] <= (1'h0 <= z9.f1);
      r4[(32'(unsigned'(4'd15)) % 200)] <= {(5'h1c & 1'h1), 1'h1, (9'sh100 >>> 2), r4};
    end else begin
      r4[33:17] <= 2'($signed((p.in0.f1 ^ 11'sh7ee)));
    end
    r4 <= ((~^c21.f0[0][0:0]) << (~&fn12('{f0:c21.f0[r5[47:47]], f1:E0_0}, z8[3:3], r5[46:12])));
    case (((1'd1 <= 4'd15) <= 66'(c23)))
      1'd0, 1'd1: begin
        r4[97] <= ((&8'd1) ? {p.in0.f0, 8'h74, r6[z8[5:2]][z8[3:3]], w20.f0} : (z8 ^ 4'h1));
      end
      default: begin
        r4[(32'(unsigned'(8'hef)) % 168) +: 33] <= (c22 - (8'(p.in1) !=? M0));
        r4 <= {w20, (15'h2f6c ^ 96'hffffffffffffffffffffffff)};
        r4 <= ({r3, z7[1]} << 5);
      end
    endcase
  end
  assign p.oh = 32'(r1) ^ 32'(^r2) ^ 32'(r3) ^ 32'(r4) ^ 32'(r5) ^ 32'(z7) ^ 32'(z8) ^ 32'(z9) ^ 32'(w20) ^ 32'(^c21) ^ 32'(c22) ^ 32'(c23);
  always @(posedge clk) if ((64'hc9d5ea1ffa64def6 != 0)) begin
    if ((^{r5, (r1[0] << 3), (10'h0 > r4)})) begin
      w20.f1 <= E0_0;
      w20.f0 <= z9.f0;
    end else begin
      w20.f1 <= E0_1;
      w20.f0 <= (130'h1 ^ z8[3:2]);
    end
    w20.f1 <= e0_t'(3'(((13'h1000 > r5) > (16'h1a78 + p.in0))));
    if ((((|11'sh2f1) ? {2{15'h0}} : {p.in1, p.in1, 1'd1}) != 0)) begin
      w20 <= (((&{z8[3 +: 3], p.in1}) >= {12'd2048, (z8 & 7'd64), 16'h4f67}) >> 2);
      w20 <= '{f0:z8, f1:E0_0};
    end else if ((|(2'd2 ^ (10'd1 + z8)))) begin
      w20 <= (~^((r5 != 0) ? 1'h1 : 10'h0));
      w20.f0[r4[58:58]] <= ((|(13'h19f8 << z9.f0[z8[3:3]][5:2])) ? ((^(16'h58bf >>> 5'(z7))) && (72'h1 != 0)) : ((12'hfff ^ 12'd2048) * (r2 + z8[5 +: 1])));
      w20.f1 <= r3;
    end else if ((3'(r3) inside {[3'd2:3'd2], 3'h1, [3'd6:3'd6], [3'd0:3'd4]})) begin
      w20.f0 <= (((9'sd290 % (z8 | 5'd1)) + (z7 < r5[93:4])) % (((^r1[1]) ? (r1[(32'(unsigned'(z8[2:2])) % 3)] | 8'd1) : (7'h78 != z7)) | 8'd1));
      w20.f0 <= z8[6];
    end
  end
  always_latch if (!clk) gen_l = (|((c22 > z7[0]) + (16'shffff ^ c21.f0)));
  assign p.o0 = ((p.in1 != $signed(z9.f0[r5[66:66]][2 +: 2])) + ((4'h8 + 15'h4000) ==? 15'b0?00?1?101?1??1));
  always @(negedge clk) begin
    if ((^r5)) begin
      if ((&((r1 ^ z8[5:4]) - {r2.f1, 12'h800, 5'd1}))) begin
        r6 <= r6;
      end else begin
        foreach (r6[i29]) begin
          r6[i29][z8[2:2]] <= E0_0;
          r6[r5[39:36]] <= (i29 & {$signed(w20.f1), (8'(i29) ==? M0)});
        end
      end
      r6[z8[6:3]] <= ((^E0_1) ^ (~$signed(((64'h8000000000000000 != 0) ? 5'h1 : 6'h3f))));
    end
    r6[r5[11:8]] <= (~|(1'd1 + w20.f0[0]));
    begin
      automatic logic [23:0] v30 = r3;
      for (int i31 = 0; i31 < 4; i31++) begin
        if ((&((i31 ^ v30) ~^ (r6[z8[5:2]][z8[6:6]] - 2'h2)))) begin
          v30[i31] = ((z9 != 0) ? z7[r4[163:163]] : v30[12:12]);
          v30[4:2] &= (~^(!v30[1:1]));
          v30 = v30;
        end else begin
          v30[(32'(unsigned'(1'd0)) % 12) +: 13] = ((6'h31 != 0) ? $signed(4'd15) : (r6[z8[5:2]][r5[88:88]] % (v30 | 24'd1)));
        end
        v30[20:11] = r5;
        if (((v30[15:13] - c23[i31]) != 0)) break;
      end
      r6 <= r6;
    end
    if ((3'(r6[3][z8[3:3]]) inside {[3'd3:3'd6], 3'b?1?, 3'b1?0})) begin
      if ((|(~5'(c23[(32'(unsigned'(r3)) % 5)])))) begin
        if ((((^4'd8) ? w20.f0[z8[2:2]] : 1'h1) > (1'(r5[(32'(unsigned'(c23[(32'(unsigned'(12'h22b)) % 5)])) % 96)]) inside {1'b?}))) begin
          r6[5][r4[40:40]] <= e0_t'(3'((9'h0 <= r3)));
          r6[z8[5:2]] <= (((c23[(32'(unsigned'(r4)) % 5)] | 15'h2e4a) - (c23[(32'(unsigned'(1'h0)) % 5)] + z9)) ^ (66'(12'hfff) ^ (c21.f0[r5[49:49]] ^ z7)));
          r6 <= r6;
        end
        begin
          automatic logic signed [1:0] v32 = (~(w20.f1 < 15'd18157));
          v32[0 +: 2] = ((~|z9.f1) + (7'(7'h6a) inside {[7'd61:7'd61], 7'b?0??1??, 7'b??0?0?0, 7'b0??1110}));
          r6 <= '{((v32 != 0) ? r5 : v32), ((5'h1 != 0) ? 3'd7 : v32), (z7 ~^ 16'shff7e), (r1[0] & c22[1]), {2{r2.f0}}, (v32[1:1] ? w20 : z9.f1), $signed(24'd2246928), r1, (c21 == c21), (2'h0 ^ c23[(32'(unsigned'(z8[5])) % 5)]), (8'(8'(32'h1)) inside {[8'd11:8'd63]}), v32[0], (~^3'h7), (z7 - v32[1]), ((&w20.f1) ? 6'sh20 : v32), (r6[6][r4[53:53]] - v32)};
          r6[z8[6:3]] <= ((v32[0 +: 2] + w20) > 9'd413);
          r6[r4[46:43]] <= 2'(((&v32) ? c22[z8[3:2]] : v32[r5[48:48]]));
        end
        r6 <= '{{(c21 - c23)}, (-$signed((8'hef - 2'd2))), (((!9'd461) + (~z9)) >> (c23 >= p.in1)), (({p.in1, 3'd0, c22, c21.f0[0][r4[192:190]]} >>> 5'(12'd0)) - 33'({z7, c23[0], z9, 13'h1b34})), 17'h1f97a, (~&(31'(7'h36) + (11'h0 ~^ 16'd0))), (r1[(32'(unsigned'((12'd2409 * p.in0.f0[z8[5:5]]))) % 3)] >= ((&10'he2) ? (r5[33:8] & r4[159:117]) : ((c23[(32'(unsigned'(z9)) % 5)] != 0) ? 8'h1 : w20))), {7'($signed(72'h1)), ((14'd12233 - r6[z8[6:3]][r4[143:143]]) - (z7 << 7)), (p.in0.f0 << 1), ((&w20.f1) ? r5[(32'(unsigned'(z9.f0[r5[19:19]][r4[149:147]])) % 57) +: 40] : 9'she6)}, '0, (((^3'h0) ? {z8[((32'(unsigned'(8'd255)) % 5) + 2)], c21} : (z7[r5[14:14]] ^ 14'd12547)) + (|2'(z8))), z7[z8[3:3]], {((1'd1 == z9.f0[z8[2:2]][5:3]) + (c23 > 11'h400)), ((r2.f0 >= z9) | (^1'sd0))}, (1'((8'({r2, r2.f1, p.in1}) ==? 8'b1??11?11)) inside {1'b?, 1'h0, 1'h0}), (~&((72'h0 <= w20.f0[1]) - ((z7[r4[42:42]] != 0) ? r5[52] : 15'h69b0))), (~|((z9.f1 != 16'sh1) ~^ (3'h0 ~^ w20.f0))), ((|(p.in1 << 5'(z9.f0[1]))) ? {z7, (z8 - 11'h5e8)} : {5{{r4[35:19], 10'sh0, 12'd19}}})};
      end else begin
        foreach (r6[i33]) begin
          r6 <= '{default:{z8[2:2], r3}};
          r6[i33][1] <= e0_t'(3'(c23));
          r6 <= '{{(i33 <= c21), ((^z9.f0) ? (r3 <= r6[r4[157:154]][z8[4:4]]) : 13'd1), $countones({c23, c21.f1, i33}), $unsigned(i33)}, (~^$clog2((p.in1 ^ w20.f0[r4[107:107]][0]))), (((w20.f0[0] << w20) >>> 7) >> ((^r3) ? r2 : p.in1)), c21.f1, (8'(p.in1) !=? M0), z9.f0, (({2{z8}} <= (i33 & r3)) >>> ((&w20) ? 9'sh1ff : c22[r4[85:84]])), ((19'(fn18(i33, i33, r2.f1)) inside {19'h0, 19'd81301}) + ((3'({<<2{r3}}) | 1'd0) * 5'h10)), c23, (|((^8'h80) ? (3'(z9.f1) inside {[3'd5:3'd7], 3'h0}) : (z8[2:2] << 0))), z8[6:3], (c23 > ((|z9.f0[z8[5:5]]) ~^ 1'(z8))), (((1'h1 >>> 1) ^ i33) << 21), (((p.in1 ^ z7) ^ (r2 > c22)) - (z9.f0[1][6:6] ? c21 : (12'h800 - i33))), '1, ((8'(8'({w20, z8[3:2], z9})) inside {8'd0}) - ((^9'd1) ? {4{r3}} : {4{c21.f0[r4[103:103]][0 +: 6]}}))};
        end
        for (int i34 = 0; i34 < 16; i34++) begin
          r6 <= r6;
          r6[r4[176:173]][z8[3:3]] <= e0_t'(3'(r2));
        end
      end
    end else if ((&{p.in0, c22, c21.f1, p.in1})) begin
      if ((|((w20 | 16'h8000) - (c22[r5[6:5]] - w20)))) begin
        if ((|((c23[(32'(unsigned'(r3)) % 5)] >> r1[1]) - 128'(16'h1)))) begin
          r6 <= r6;
        end else begin
          r6 <= '{8'd18, r5[(32'(unsigned'(4'h0)) % 94) +: 3], p.in1, c23[2], 6'h3c, 1'sh0, r4, 16'd44400, w20, c23[(32'(unsigned'(r1)) % 5)], r1[(32'(unsigned'(c22[1])) % 3)], p.in1, r5, E0_1, 4'd1, c22};
        end
        foreach (r6[i35]) begin
          r6[z8[6:3]] <= ((i35 ^ i35) - c22);
        end
        if (((1'h1 < z8[((32'(unsigned'(16'd65535)) % 5)) + 2 -: 1]) <<< 5'(w20))) begin
          r6[13] <= (((c21.f1 | 3'h7) * (z7 << 5'(z7))) & 33'((8'h66 >>> z8)));
        end else begin
          r6[12] <= ((^c23[2]) ? (c22 - 4'h0) : {3{10'hd3}});
          r6[2] <= {((8'(p.in1) ==? M0) ^ ((^4'h0) && (^z7))), ((c23[(32'(unsigned'(24'h6a4e73)) % 5)] + 2'h1) * 4'h1), (unsigned'(12'sd2048) inside {[12'd3080:12'd3440], 12'b10?????01??1, [12'd3335:12'd4015], 12'b?1011?0?0001})};
        end
      end
    end else begin
      r6[r5[27:24]][r4[85:85]] <= e0_t'(3'(((|r3) > 32'(r2.f0))));
      r6[10] <= (6'({(c22[z8[6:5]] << c21.f1), E0_1} ** 0) >>> 5);
    end
  end
  assign p.o1 = (($clog2(c21.f0) >> 5'(r2.f0)) ^ ((z7[0] != 0) ? (2'h0 ^ 9'h1fa) : $signed(c23[3])));
  initial begin : pr44
    static logic [6:2] v42 = 5'h1c, v43 = 5'd17;
    forever begin
      @(posedge clk);
      #4;
      @(negedge clk);
      z8 <= (1'((~|7'h77)) inside {1'h1, 1'h1, 1'b0});
    end
  end
  always_ff @(posedge gclk) begin
    do28();
  end
  always_ff @(posedge dclk) begin
    priority case (5'(({r5[(32'(unsigned'(z8[((32'(unsigned'(z9.f1)) % 5) + 2)])) % 96)], 17'h19193} - (r6[2] % (12'd2070 | 12'd1)))))
      5'd1: begin
        {r1, r5} <= r5;
        r1[(32'(unsigned'(r3)) % 3)] <= e0_t'(3'($signed((32'sh80000000 - r5[65:56]))));
      end
      5'd29: begin
        if ((|({r5[8:3], z8} + (7'h40 != r3)))) begin
          r5 <= (12'sd4095 | $unsigned(r1[(32'(unsigned'((17'h1 ^ r6[r5[32:29]]))) % 3)]));
          for (int i36 = 0; i36 < 3; i36++) begin
            r1 <= (((i36 < z9.f0) + (r3 >= i36)) ~^ 4'd12);
            r5 <= ((((z9.f0 ^ r6[i36]) <= (r5[(32'(unsigned'(z8[2:2])) % 96)] | r5[i36])) + $signed((7'd1 == i36))) !=? 1'b?);
            r1 <= ((r3 | r6[2][r5[39:39]]) >>> 0);
          end
          r1 <= (((z9.f1 - 13'ha9f) <= 32'(6'd32)) + ({11'd811, z8} ^ 72'h1));
        end
        if ((&{(16'h80b4 - 6'h3f), 14'sd2905})) begin
          foreach (r1[i37]) begin
            r5 <= (24'd7388548 & 3'(z9.f1 ** 1));
            r5[19:15] <= 96'((((12'h23e != 0) ? (r1 ^ r3) : z9) ^ z8));
            r1 <= ((($signed(r5[14:4]) <= (i37 % (r1[1] | 3'd1))) >>> {i37, r3, z8[((32'(unsigned'(r3)) % 3) + 2) +: 3]}) <<< 2);
          end
          case (2'(13'h1f96))
            2'd0, 2'd1: begin
              {r5, r1} <= ((&((^z8[2 +: 5]) ? 10'd378 : 6'sh35)) ? ((128'h80000000000000000000000000000000 * r4) >= (14'd15287 / (13'd3050 | 13'd1))) : ($countones(z9.f0) - r1[(32'(unsigned'(r4)) % 3)]));
            end
            2'd2, 2'd3: begin
              {r1, r5} <= (((r5[25:0] ^ 3'h1) ~^ (r3 == r3)) ~^ ({13'h1000, r5[2], r5[(32'(unsigned'(r1)) % 96)]} ^ ((4'shb != 0) ? z9.f1 : r5[(32'(unsigned'(3'sd0)) % 65) +: 32])));
              r1[0] <= e0_t'(3'((((&fn12(2'd1, '{f0:r5[26:1], f1:e0_t'(3'(13'd1))}, z8[5:2])) + $clog2(200'(5'd16))) > ((^(z8 >>> 6)) ? ((1'h1 >>> 2) ~^ (r6[r5[69:66]][z8[5:5]] + 7'd29)) : (5'((5'hc + r5[26 +: 4])) inside {5'h0, [5'd3:5'd8]})))));
              r1 <= r3;
            end
            default: begin
              r1[(32'(unsigned'(65'h0)) % 3)] <= e0_t'(3'((8'(c_mix(1'h0, 5'h12)) !=? M0)));
              r5[10:1] <= {((^14'd11792) ? r4[((32'(unsigned'(8'h1)) % 164)) + 36 -: 37] : 16'hee38), ((&r3) ? r6[r4[112:109]] : 14'h3fff), (9'h0 + 2'h0)};
            end
          endcase
        end else if ((r5 != 0)) begin
          if ((!(r5 ^ 5'h1f))) begin
            r1 <= r4[(32'(unsigned'({14'h3fff, 1'h1})) % 200)];
            r1[1] <= e0_t'(3'((z9 + r1)));
          end else begin
            r5 <= ((r1[2] * 32'h80000000) == (^z8[2:2]));
            r5[18] <= (r5 | 13'h15cf);
            r1[(32'(unsigned'(r1)) % 3)] <= E0_1;
          end
        end
      end
    endcase
  end
  always_comb begin
    do24();
  end
endmodule
module dut #(parameter int W = 16) (input logic clk, input logic rst_n, input logic clk2,
  input e0_t [1:0] in0, input logic [0:7] in1, input s0_t in2, input logic [2:5] in3, input s0_t in4,
  output logic [1:8] o0, output logic signed [0:0] o1, output logic [3:2][3:0] o2, output logic signed [30:0] o3, output logic [31:0] oh);
  logic [5:16] r56 = 12'h1;
  logic [0:4][67:0] r57 = '0;
  logic [W-1:0] r58 = 8'hff;
  logic r59 = 1'h0;
  logic signed [1:2] r60 = 2'sh1;
  logic [W-1:0] r61 = 8'h0;
  int ac62 = 0, ac62_n = 0, ac62_c = 0;
  int ac63 = 0, ac63_n = 0, ac63_c = 0;
  p_m0 b68();
  logic nclk = 1;
  p_m0 b70();
  logic [15:0] l71 = 16'h8000;
  logic en72 = 0;
  logic gen_l = 0;
  wire gclk;
  function automatic logic [9:2] fn64(input s0_t a0, input s0_t a1);
    logic [9:2] res = 9'(13'sh1fff);
    if ((&((|res) ? {12'sh0, res} : (31'h7fffffff ^ res[9:4])))) begin
      res ^= (5'sh0 - (160'ha1789001572e00dc07a4176250eebd39331ed5df + 7'h59));
    end
    if ((|2'sh1)) return $unsigned($clog2(7'h0));
    return res;
  endfunction
  function automatic logic [71:0] fn65(input logic [4:0] a0, input logic [15:0] a1, input logic [23:0] a2);
    logic [71:0] res = ((a2[((32'(unsigned'(6'h15)) % 2)) + 22 -: 23] ^ 4'sh1) & {11'd17, 10'sd83});
    res = ((&{7'h40, 12'd4095}) ? (((15'd16868 + a1[(32'(unsigned'(96'h0)) % 15) +: 2]) ~^ 9'h1) >>> (a2[0 +: 24] - 6'd53)) : ($signed({4'd12, 3'sd2}) - {8'd126, {8'h9a, 8'h1, 31'hdcddd77}, 31'd1073741824, res[20 +: 40]}));
    res[(32'(unsigned'(4'h0)) % 72)] = ((((17'd1 > 128'hffffffffffffffffffffffffffffffff) >>> 2) - ((3'h1 >>> 5'(14'h0)) ~^ {15'sh4000, 12'sh4fd, 2'd0})) - ((8'(8'({13'h1fff, res[5:1], 130'h250ef64e7274a7177e72ac4cd0525ab4c})) inside {8'hff, 8'ha4, 8'b?011?00?, 8'd11}) & ($signed(a1) + (5'({<<{5'h1f}}) | 1'd0))));
    if (((200'h1 >>> 5'(res[(24) + 5 -: 6])) >= a2)) return (~|(3'd7 >> 31'd848123271));
    return res;
  endfunction
  function automatic logic [23:0] co66(input e0_t a0, input logic [7:0] a1, input e0_t a2);
    e0_t d[];
    logic [23:0] z = '0;
    d = new[int'(a1[3:0]) + 2];
    foreach (d[i]) d[i] = a2;
    d[a1[3:0]] = a2;
    d = new[d.size() + 3](d);
    begin
      int e[5], o[2:6];
      foreach (e[i]) e[i] = i * 3 + int'(a1);
      c_reverse(e, o);
      foreach (o[i]) z = (z << 1) ^ o[i];
    end
    foreach (d[i]) z = (z << 1) ^ d[i];
    z = z ^ d.size();
    return z;
  endfunction
  task automatic do79();
    r61[3:1] <= $onehot({3{$root.t.dut.u67.z9.f0}});
  endtask
  as81: assert property (@(posedge clk) ac63_n > 4 && $changed((19'(b70.o1) inside {[19'd367072:19'd457585], 19'b01?0??1??0011????1?, 19'h0})) |=> (((&16'sd1) || in3[(b70.oh[6:5] + 2)]) == $past(((&16'sd1) || in3[(b70.oh[6:5] + 2)])))) else ac63_c = ac63_c + 1;
  assign b70.in0 = {5{((^11'd1) ? b68.oh : b68.o1)}};
  always_latch if (en72) l71 = ((16'h7c8c | r59) >>> 5'(r61[3 +: 13]));
  always @(negedge clk) ac62 <= ac62_c;
  always_ff @(posedge clk) begin
    as80: assert ((^((1'd1 + 15'h1aa5) * ($root.t.dut.u67.r3 <<< 4)))) else ac62_c <= ac62_c + 1;
  end
  always_ff @(negedge clk) begin
    r58 <= (({$root.t.dut.u67.r3, ac62, 16'h1, in2.f0[0][4:3]} << 34) ^ (b70.o0[b68.o0[1:0]] ~^ (13'h1dbe ~^ b68.oh)));
    for (int i73 = 0; i73 < 16; i73++) begin
      r56[((32'(unsigned'(b68.o0[2:1])) % 9) + 5) +: 4] <= ($signed((ac62 & i73)) & ((^i73) ? (r56 | r59) : (32'({<<3{i73}}) | 1'd0)));
      r56[13:16] <= ($countones(in3) - ((-i73) != $signed(b68.o0[r61[2:1] +: 1])));
    end
  end
  assign gclk = clk & gen_l;
  assign oh = 32'(^r56) ^ 32'(^r57) ^ 32'(r58) ^ 32'(r59) ^ 32'(r60) ^ 32'(r61) ^ 32'(ac62) ^ 32'(ac63) ^ 32'(b68.o0) ^ 32'(^b68.o1) ^ 32'(b68.o2) ^ 32'(^b68.oh) ^ 32'($root.t.dut.u67.z7) ^ 32'($root.t.dut.u67.z9) ^ 32'($root.t.dut.u67.r3) ^ 32'(b70.o0) ^ 32'(b70.o1) ^ 32'(b70.o2) ^ 32'(^b70.oh) ^ 32'(l71);
  always @(negedge clk) ac63 <= ac63_c;
  always_ff @(negedge clk) en72 <= (&(($root.t.dut.u67.r3 <= b70.o1) | (b70.o0[0 +: 2] | in4)));
  always_ff @(posedge gclk or negedge rst_n) begin
    if (!rst_n) begin
      r61 <= 8'd0;
    end else begin
      do79();
    end
  end
  always_latch if (!clk) gen_l = (|(4'd9 - {ac63, 1'h0, $root.t.dut.u67.z9.f0[r60[1:1]][2:1]}));
  m0 #(.M0(8'b?111?101)) u67 (
    .rst_n(rst_n),
    .clk(gclk),
    .p(b68),
    .clk2(clk2));
  assign b68.in1 = ($unsigned(8'd154) << 5'(ac63));
  assign o2 = ($onehot((&8'sh1)) ^ (r59 ? ((&r61[5:2]) ? b70.o1.f1 : b70.o0) : (2'sh0 + in2.f0)));
  assign o3 = 8'(2'((b70.o2.f1 & 127'sh628813d0f59c61dc4106b6efaacb2698)));
  assign b70.in1 = ((16'hffff > b68.o2.f1) - (16'(r58) inside {16'b11??10??1?1?01?0, 16'h8000, [16'd22781:16'd49461], [16'd20208:16'd28842]}));
  assign o1 = {(7'({<<2{7'd127}}) | 1'd0), (in4.f0[r59] > $root.t.dut.u67.r3)};
  m0 u69 (
    .clk2(clk2),
    .rst_n(rst_n),
    .p(b70),
    .clk(nclk));
  assign o0 = (~|l71[(32'(unsigned'(in3[5])) % 14) +: 3]);
  always_ff @(posedge clk) begin
    if ((4'hf != 0)) begin
      if ((&({1'd1, $root.t.dut.u67.r3, 17'h1f4fc} % (b70.o2 | 19'd1)))) begin
        r57[2] <= ((($countones($root.t.dut.u67.z9.f1) ^ (b68.o2.f0 ^ 9'h2)) + (($root.t.dut.u67.r3 >= b68.o2.f1) | {3{4'h0}})) | 129'(((b68.oh ^ r59) >= (b70.o2.f1 <= r61))));
        if ((32'd139938422 != 0)) begin
          r57[4] <= (1'(130'h343744e849cf47b19d87dee5132e0ee4c) >>> 0);
          r57 <= (b70.o1 << 5'(b70.oh[24:1]));
        end
      end else begin
        priority case (1'h1)
          1'd0, 1'd1: begin
            r57[2][29:25] <= ((|in0[b70.oh[28:28]]) ? (b70.o0 - b70.o2) : 16'd4647);
            r57[(32'(unsigned'(2'h2)) % 5)] <= ((!7'h1) ~^ ((^24'h572d70) ? b70.oh : 1'd0));
          end
        endcase
        unique case (2'({(13'h1e35 & b70.oh[2:0]), 160'h1}))
          2'd1: begin
            r57[4][67:28] <= ($unsigned(r59) >>> 5'(9'h179));
            r57 <= {{(15'h37c4 & b70.o1.f1), $root.t.dut.u67.z9, r56[5 +: 12]}, (11'h1 / (in0[1] | 3'd1))};
          end
          2'd0, 2'd2, 2'd3: begin
            r57 <= (r61 - 12'sd2048);
            r57 <= ((&9'h1ff) ? ((&in3) ? 6'h3f : b70.o0) : (b70.o0 + ac62));
          end
        endcase
        r57[(32'(unsigned'(b70.o1.f0)) % 5)] <= 130'hd4e4932ad9e87a2f1c9a8a9725c97972;
      end
    end
  end
  always @(posedge clk) begin
    if (!rst_n) begin
      r59 <= 1'h1;
    end else begin
      if ((|8'h1c)) begin
        r59 <= $countones((($root.t.dut.u67.z9 >= 6'h6) < in1[0:1]));
      end else begin
        case ((b70.o0 > (9'h100 & 8'h0)))
          1'd1: begin
            r59 <= (((9'h100 != 0) ? {3'd7, 9'h1ff} : c_mix(12'hdc1, b68.o2.f1)) + (((|16'd26029) ? r59 : b70.o2) - (4'h1 >>> 2)));
            r59 <= $unsigned(($onehot0(b68.o0[1:0]) / (b68.o1 | 19'd1)));
            r59 <= ($clog2(24'he3f807) << 21);
          end
        endcase
        if ((&$signed(b70.oh[13:2]))) begin
          r59 <= 63'(((r58 == 1'h1) ? {b68.oh, b70.o0, 7'd0, b70.o0} : ((&b70.o2.f0[1]) ^ ((|9'd256) ? 9'sh100 : b70.o1.f1))));
        end else if (($onehot(14'h0) - 1'(r57[(32'(unsigned'(4'sd13)) % 5)]))) begin
          r59 <= (|4'h8);
          r59 <= (r59 <= 11'h400);
          r59 <= {(-r59), in3, $unsigned(r59), 32'd2147483648};
        end else if ((&(6'h3f << in0[0]))) begin
          r59 <= {((7'h76 ~^ {5'd12, 32'h80000000}) + ((8'd38 >>> 5'(in1)) * (19'(b70.o1) inside {19'd470544, 19'b?0?000??????????10?, 19'b?100??0??00?0?11?10, [19'd221134:19'd250387]}))), $signed(((2'h3 <<< $root.t.dut.u67.z9) << 1)), ({2{{b70.o0, b70.o1, 6'd1, r59}}} * ((b70.o0[(2) + 0 -: 1] >>> 2) | c_mix(in4, b68.oh[30]))), 1'((($root.t.dut.u67.z9 < $root.t.dut.u67.r3) + 1'(b70.o2.f1)))};
          r59 <= $root.t.dut.u67.z9;
        end
        r59 <= ($clog2((~$root.t.dut.u67.r3)) - (~^(~|(15'h7fff ^ r59))));
      end
      if (((b70.o0[2 +: 2] != 10'sd512) == {b70.o2, 12'd2537, in0})) begin
        begin
          automatic logic [2:0] v74 = ({in1, 2'd2, in2} != (b68.o1 !=? 19'b0?1?0?0?1?0?01?101?));
          v74[0:0] = 32'(b68.o2.f1);
          r59 <= $signed(v74[0:0]);
          r59 <= (r59 ? (v74 > 128'h3705dfeb636ca176c6c7434ae2d24910) : (8'h1 << 1));
          r59 <= {((|v74) ? $root.t.dut.u67.r3 : b68.o1.f1), {3{b70.oh[8]}}, 5'd0, (^5'sh1f)};
        end
        if ((&({in1, $root.t.dut.u67.r3, b70.oh, in4.f1} ^ $unsigned($root.t.dut.u67.z9)))) begin
          r59 <= (1'(3'sh3) + $unsigned(b70.o1));
          r59 <= (1'(((b70.oh[0 +: 32] + $root.t.dut.u67.r3) <= {$root.t.dut.u67.z9, 4'd7, b70.o2.f0, 12'd2048})) inside {1'h0, [1'd1:1'd1]});
          r59 <= 4'h1;
        end else if (((r58[9] / (b70.o0[in3[4:5]] | 1'd1)) >> 5'(b70.oh))) begin
          r59 <= {r61[14:13], 5'h10};
          r59 <= b70.o2.f1;
          r59 <= ((b68.o2.f1 != 0) ? 7'd1 : in2.f1);
        end
        begin
          automatic longint v75 = (8'(8'({64'shffffffffffffffff, b70.o1.f0[r58[10:10]][2:0], 96'h0, $root.t.dut.u67.r3})) inside {8'h5c, 8'b??100??0});
          r59 <= (($root.t.dut.u67.r3 > $root.t.dut.u67.z9.f0) + {4{in0[in1[0:0]]}});
          r59 <= (^(b70.o2.f1 >= ({b70.o2.f1, 3'h2} ^ {v75, 15'h0, 1'sh1, ac63})));
          r59 <= ((r58 * r56) >>> v75);
        end
      end else begin
        unique case ((3'd1 * ($root.t.dut.u67.r3 < b68.o0)))
          3'd5: begin
            r59 <= b70.o2;
            r59 <= in4;
          end
          3'd1, 3'd4: begin
            r59 <= (((&{7'h69, b70.o0[2:0]}) ? ((&8'hfb) - $signed(b70.o1.f1)) : {3{(5'sd28 << 2'h3)}}) % ($unsigned({7'h7f, $root.t.dut.u67.r3, (12'hb04 ^ 5'h1f), 8'hff}) | 30'd1));
            r59 <= ((|$root.t.dut.u67.r3) ? 17'h1 : ((72'he9ad479df6572b181f + 5'sh1f) - b70.o1.f1));
          end
          3'd0, 3'd3: begin
            r59 <= ((|$root.t.dut.u67.z9) ? 1'sh0 : 2'sh3);
            r59 <= fn65((b70.o0 + 11'd1), $countones(7'h9), (14'h3fbf ^ 5'd16));
            r59 <= {15'd32767, 7'd122, 200'(r57), (1'h1 >> 5'(b68.oh))};
          end
          3'd6: begin
            r59 <= $unsigned((r60 - 1'h0));
            r59 <= {(b70.oh - 1'h1), 5'd31, ac63};
            r59 <= {4'shb, 1'd0, 9'sh1ff};
          end
        endcase
        r59 <= (12'(12'h0) ^ (in3 - $root.t.dut.u67.r3));
      end
      begin
        automatic logic signed [16:0] v76 = 72'({12'sh800, $root.t.dut.u67.z7, 9'h0});
        begin
          automatic int v77 = '1;
          v76 = (unsigned'(8'($signed((r60[1] ? b68.oh : v76)))) inside {8'h80, [8'd151:8'd203]});
          v76 += (in1[b68.oh[14:12]] ^ v76);
        end
        r59 <= {b70.o0, in3, 3'h4, v76};
        r59 <= (b68.oh[6] - $root.t.dut.u67.z9.f1);
      end
      begin
        automatic logic [159:0] v78 = (b70.oh ~^ (1'h1 ? in3[4:5] : 1'd0));
        case ((&(v78 - b68.o1.f0))) inside
          1'b?: begin
            r59 <= v78[9:5];
            r59 <= 96'((1'h0 + 14'h3fff));
          end
          1'b1, 1'b1: begin
            r59 <= (v78 * b70.o2);
            r59 <= ((((v78 != 0) ? {v78, b70.oh, b70.oh[11:4]} : $onehot(b70.o2.f1)) != 0) && (^((b70.o2 ~^ v78) + (v78[(32'(unsigned'(v78[(32'(unsigned'(5'd0)) % 125) +: 36])) % 160)] - b70.o2.f1))));
          end
          1'b?, 1'b?: begin
            r59 <= v78[31:2];
            r59 <= ({(v78 & 72'h79da460bd2933151ed)} ^ {b70.o0, v78, b68.o1});
            r59 <= {4{{r61[in3[2:5]], 8'hd0, $root.t.dut.u67.z9.f0[in3[3:3]], b70.oh[b68.oh[28:24]]}}};
          end
          1'b?, 1'b?: begin
            r59 <= ((200'h1 <<< 5'(v78)) - (~&((|8'sh1) ? v78 : v78)));
            r59 <= (($root.t.dut.u67.z9 >= v78[3:0]) ? ((v78 != 0) ? (8'hff <<< 5'(b70.o1)) : (v78[(32'(unsigned'(b70.o0)) % 143) +: 18] | 8'd245)) : ((&$root.t.dut.u67.z9.f0[b68.oh[22:22]][1:0]) ? {3{b70.oh}} : (v78 ^ b70.o1)));
          end
          1'b0, 1'b0: begin
            r59 <= 3'((($countones(b70.o1.f0[b70.oh[7:7]][4:1]) | {4{$root.t.dut.u67.z9.f1}}) / (b70.o2.f1 | 3'd1)));
            r59 <= (((c_mix(r58[3:1], v78) <<< 11) + (^(v78[(32'(unsigned'(9'd511)) % 126) +: 35] == $root.t.dut.u67.r3))) + (($unsigned(r58) < (-8'sh80)) <= ((v78[53:41] << b70.o2) != {b70.o0[3:1], $root.t.dut.u67.r3})));
          end
        endcase
        casez (1'(((b68.o1 ~^ $root.t.dut.u67.z9.f0[in1[1:1]]) | ((b70.o1.f0 != 0) || (|r56)))))
          1'b?, 1'b?: begin
            r59 <= $unsigned(({3{(~^$root.t.dut.u67.z9.f1)}} - (20'((r56[((32'(unsigned'(v78[25])) % 12) + 5)] ^ v78[116:97])) inside {20'h1, 20'h92dab})));
          end
          1'b?, 1'b0: begin
            r59 <= (1'((13'h1 < b70.oh[10])) inside {[1'd1:1'd1], 1'b?, [1'd1:1'd1]});
            r59 <= ($countones(2'h2) | in1[0:0]);
            r59 <= (((1'd1 <= b70.o2.f0[0]) * (b70.o0 <= $root.t.dut.u67.r3)) << (127'h40f0c15dfbdcb8112334fc7ef4b372ac + 2'h1));
          end
          1'b?: begin
            r59 <= (((|$root.t.dut.u67.r3) && (|v78[33:31])) ? ($signed(in3[2:2]) & (8'd0 ^ $root.t.dut.u67.r3)) : (($root.t.dut.u67.z7[1] & b70.o0) ~^ $root.t.dut.u67.r3));
            r59 <= (~|32'((9'h81 + 1'sd1)));
            r59 <= (b68.o0 - v78[(32'(unsigned'(b70.o0)) % 134) +: 27]);
          end
          1'b1: begin
            r59 <= (v78 != r61[5:2]);
            r59 <= (-(~r57[(32'(unsigned'(r61)) % 5)]));
          end
          1'b1, 1'b1: begin
            r59 <= (({4{b70.o0}} ~^ ((40'h3d11f0d289 != 0) ? v78[33:25] : b70.o1)) > b70.oh);
          end
        endcase
      end
    end
  end
  assign b68.in0 = '{f0:{r59, ac62}, f1:e0_t'(3'({ac63, 8'd1, 127'h0}))};
  always @(clk) nclk = ~clk;
  always_ff @(posedge clk) if (ac63_n < 9) ac63_n <= ac63_n + 1;
endmodule
module t;
  logic clk = 0, rst_n = 1, clk2 = 0;
  int cyc = 0;
  localparam int W = 16;
  logic [63:0] s0 = 64'h9b86368644700c89, s1 = 64'h334f4d2f2ab7c327;
  function automatic logic [63:0] nx(input logic [63:0] v);
    v ^= v << 13; v ^= v >> 7; v ^= v << 17; return v;
  endfunction
  e0_t [1:0] in0 = 6'h20;
  logic [0:7] in1 = '0;
  s0_t in2 = '0;
  logic [2:5] in3 = 4'd3;
  s0_t in4 = 19'd1;
  logic [1:8] o0;
  logic signed [0:0] o1;
  logic [3:2][3:0] o2;
  logic signed [30:0] o3;
  logic [31:0] oh;
  dut dut(.clk(clk), .rst_n(rst_n), .clk2(clk2), .in0(in0), .in1(in1), .in2(in2), .in3(in3), .in4(in4), .o0(o0), .o1(o1), .o2(o2), .o3(o3), .oh(oh));
  always @(posedge clk) begin
    s0 <= nx(s0); s1 <= nx(s1 + 64'd1); cyc <= cyc + 1;
    if (s1[1 +: 2] == 0) in0 <= 6'(s0 >> 1);
    in1 <= 8'(s0 >> 10);
    in2 <= 19'(s0 >> 19);
    in3 <= 4'(s0 >> 5);
    in4 <= 19'(s0 >> 14);
  end
  initial begin #2; forever #26 clk2 = ~clk2; end
  initial begin
    for (int k = 0; k < 60; k++) begin
      #5 clk = 1; #2 rst_n = (k % 23) != 3;
      #1 $display("%0d %h %h %h %h %h", cyc, {o0}, {o1}, {o2}, {o3}, {oh}); #2 clk = 0;
      #3 $display("%0d %h %h %h %h %h", cyc, {o0}, {o1}, {o2}, {o3}, {oh});
    end
    $finish;
  end
endmodule
