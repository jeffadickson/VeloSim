// random design, seed 88200041
typedef enum logic [3:0] {E0_0 = 4'ha, E0_1 = 4'h0, E0_2 = 4'h4} e0_t;
typedef logic signed [4:0] v0_t;
typedef struct packed {logic [30:0] f0; logic [8:0] f1; logic [2:0][8:0] f2;} s0_t;
typedef struct packed {s0_t f0; s0_t f1;} s1_t;
typedef struct packed {s0_t f0; logic [8:0] f1; logic [11:0] f2;} s2_t;
typedef struct packed {logic signed [0:0] hi; logic [14:0] lo;} h0_t;
typedef union packed {logic [3:0][3:0] m0; h0_t m1; logic [15:0] m2;} n0_t;
module m0 #(parameter int W = 33) (input logic clk, input logic rst_n, input logic clk2,
  input logic signed [128:2] in0, input byte in1, input v0_t in2, input logic [3:0] in3, input logic [31:0] in4,
  output logic [31:0] oh);
  longint r2 = 64'sh0;
  logic [16:0] r3;
  longint r4 = 64'sh8000000000000000;
  logic dclk = 0;
  logic [1:0] dcnt = 0;
  e0_t c5;
  n0_t c6;
  n0_t c7;
  logic [16:0] w8;
  task automatic do9();
    r3 <= (in0 >> 77);
  endtask
  always @(posedge dclk) begin
    case ((unsigned'(8'(((|r4) ? r4 : 72'sh0))) inside {[8'd27:8'd120]}))
      1'd0, 1'd1: begin
        for (int i11 = 0; i11 < 4; i11++) begin
          priority case (1'({r4, r4, r4}))
            1'd1: begin
              r4 <= {2{i11}};
              r4 <= (r4 ^ r4);
              r4 <= ($countones((~|((r4 != 0) ? r4 : r4))) | ((((^i11) ? r4 : r4) & (r4 ^ 9'hef)) >>> ((i11 != 0) && (&i11))));
            end
            default: begin
              r4 <= (E0_2 << i11);
              r4 <= {3{(r4 > i11)}};
              r4 <= r4;
            end
          endcase
          unique case (((r4 >> 5'(r4)) >= (15'd32767 + r4)))
            1'd0: begin
              r4 <= (i11 + r4);
            end
          endcase
          r4 <= ($unsigned(8'h1) ^ 16'(r4));
        end
      end
      default: begin
        r4 <= ((r4 < r4) != r4);
      end
    endcase
  end
  assign w8 = (!(7'h7e + 4'((|r3))));
  always @(posedge clk) dclk <= ~dclk;
  always_comb begin
    c5 = E0_0;
    c6 = ((^16'h8000) ^ (24'd16777215 ^ 16'd0));
    c7 = ((|r2) ? r2 : in0);
    case (2'(({c6, in1} <<< 5'(c7.m0))))
      2'd0, 2'd3: begin
        {c6, c7} = ((|in0) ? ((3'd0 * r3) ^ $signed(16'd37740)) : (((9'sd39 != 0) ? 6'h37 : 7'h7f) >= ((&r2) ? 8'd19 : 9'h65)));
      end
      2'd1: begin
        c5 = c5;
        c7.m1 = {((^c5) ? c7 : 5'h8), 16'hbeed, c5};
        c5 = E0_2;
      end
      default: begin
        c5 = E0_2;
        c7 = (c7.m2[4] * 8'sd218);
      end
    endcase
    if ((unsigned'(8'(r4)) inside {8'h1, 8'b00???011})) begin
      c6 = (in0 % ((((|3'd1) ? (~|r3) : 16'(r2)) == (^12'sh5a0)) | 1'd1));
      c6.m0 = c5;
      c5 = e0_t'(4'((((in1 * 8'shff) >>> 7) * ((13'h0 < c5) + (E0_1 - in4[(32'(unsigned'(in4)) % 7) +: 26])))));
    end else if ((|((&14'h2000) ? (8'd106 + r2) : {c6.m1.hi, E0_0, 5'h1f}))) begin
      c7 = ((8'({c7.m1, c7}) ==? 8'b???0?10?) >>> 1);
    end else begin
      c5 = e0_t'(4'((({(7'd73 | in2), in4, {7'd127, r3}} ^ {(~&12'hfff), c7.m1}) ~^ (((13'h1747 / (r3 | 17'd1)) <<< 3) & (15'h2ef2 ~^ (-r4))))));
      c5 = E0_0;
    end
  end
  always_ff @(posedge clk) begin
    r2 <= (c5 * (((r3[9:9] ~^ 5'h9) >= (in4[16:8] ~^ 66'h3bda2f469f1da0c05)) ^ ((c7 | 8'h0) & {5{5'sh1}})));
    r2 <= ($signed(c7.m1.lo) ==? 15'b110?101?0010010);
    begin
      automatic logic [15:0] v10 = 7'((in1 - w8));
      v10[(32'(unsigned'(E0_1)) % 5) +: 12] = ((((v10[in3[3:0]] ^ (33'h0 > v10)) * {(c7 - c5), v10[6]}) != 0) && ({v10, ((|v10[(32'(unsigned'(w8)) % 14) +: 3]) ? 7'd1 : 5'h1f)} <= $signed((c7.m2 ~^ in3))));
      r2 <= (in3[0:0] % (v10[14:7] | 8'd1));
      r2 <= ((c6.m2 > r3[9]) - 4'h0);
      r2 <= ({5{(|(v10 % (v10[(32'(unsigned'(r3[(32'(unsigned'(in2)) % 17)])) % 9) +: 8] | 8'd1)))}} | {(in4[(32'(unsigned'(v10[w8[10:7]])) % 13) +: 20] ^ 100'h0)});
    end
  end
  always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
      r3 <= '0;
    end else begin
      do9();
    end
  end
  assign oh = 32'(r2) ^ 32'(r3) ^ 32'(r4) ^ 32'(c5) ^ 32'(c6) ^ 32'(c7) ^ 32'(w8);
endmodule
module bank #(parameter int N = 0) (input logic clk, input logic [63:0] d, output logic [63:0] q);
  logic [4095:0] wide = 0; logic ck; logic [63:0] a = 0, b = 0, c = 0, e_ = 0; logic [2:0] f = 0;
  logic l, e;
  if (N % 7 == 3) begin always_latch if (!clk) l <= d[N % 64] ^ d[(N * 5) % 64]; always_comb e <= l; assign ck = clk && e; end
  else assign ck = clk;
  always_ff @(posedge ck) begin a <= a + d; b <= a ^ {b[62:0], b[63]}; end
  always_ff @(posedge clk) begin f[0] <= d[N % 64]; if (d[5:0] == 6'(N)) begin e_ <= d; wide <= {wide[4031:0], d}; end end
  always_ff @(posedge clk) begin f[1] <= f[0] ^ d[1]; if (d[N % 60 +: 3] == 0) c <= c ^ d; end
  always_ff @(negedge clk) f[2] <= f[1];
  assign q = a ^ {b[31:0], b[63:32]} ^ c ^ e_ ^ wide[4095:4032] ^ wide[127:64] ^ 64'(f);
endmodule
module dut #(parameter int W = 70) (input logic clk, input logic rst_n, input logic clk2,
  input logic [65:0] in0, input v0_t in1,
  output n0_t o0, output e0_t o1, output logic [31:0] oh);
  e0_t [1:0] r12 [64] = '{default:8'h26};
  e0_t [1:0] r13 = 8'h1;
  logic [8:0] r14;
  logic dclk = 0;
  logic [1:0] dcnt = 0;
  logic [16:0] l19 = 17'h0;
  logic [0:7] x20;
  logic [31:0] q22;
  logic nclk = 1;
  logic [127:0] q24;
  logic [127:0] q26;
  logic [63:0] m28, m28q [70];
  logic [63:0] m27;
  function automatic int tk15(input e0_t a0, output int z);
    z = 16'd43212;
    if ((&$unsigned({11'ha6, 8'd255, z, a0}))) begin
      z = 14'sd418;
      z = z;
      if ((&((z != 0) ? 6'd0 : (16'sh4469 ~^ 1'sh0)))) begin
        z = {4{16'h8000}};
        z = $signed(((&13'hf9c) ? z : a0));
      end
    end else begin
      case ((1'((~&z)) inside {1'd1, [1'd0:1'd0], 1'h1, [1'd1:1'd1]})) inside
        1'b0, 1'b0: begin
          z = 8'd235;
        end
        default: begin
          z = {((6'h3f + 15'd32767) ^ (7'd89 < 5'h1f)), {$signed(13'hc21), (1'h0 ^ 1'sh0)}, $unsigned(16'h3df2), ((10'd1 - a0) - ((^9'hb8) ? 6'h3f : 16'd0))};
          z = (-5'h1);
        end
      endcase
    end
    for (int i16 = 0; i16 < 4; i16++) begin
      for (int i17 = 0; i17 < 32; i17++) begin
        z = z;
        z = ($signed(((a0 % (8'd127 | 8'd1)) * $signed(200'shad1d740b2618a195c37d0c1fdd52d7efbfdd8e48c16e464b69))) <<< 5'(z));
      end
    end
    return 1;
  endfunction
  function automatic int tx18(input n0_t a0);
    string s, u;
    int h = 7;
    s = $sformatf("%0p", a0);
    h = s.atohex();
    foreach (s[i]) h = h * 31 + s[i];
    return h;
  endfunction
  task automatic do38();
    if ((|((1'd1 << 11'sh0) ^ tx18(q24)))) begin
      if (((E0_2 ^ x20) >= ((|9'h100) ? 15'sh7fff : in1))) begin
        if ((&((~m27) - q24))) begin
          r14[1 +: 6] <= $signed(((m27[62] - E0_0) - {8'h15, 1'sh1, 3'h1}));
          r14[(32'(unsigned'(96'sh800000000000000000000000)) % 9)] <= (13'h1fff & 200'hffffffffffffffffffffffffffffffffffffffffffffffffff);
          r14 <= ({32'shffffffff, 8'd128} >>> 5'(11'sh0));
        end else begin
          r14[8:3] <= tx18(((in1 + t.dut.u21.w8[14]) | (12'she30 < 96'h69f1c0114eeb67db0cdf9d3b)));
          r14[2 +: 2] <= '0;
          r14 <= 32'(17'((16'hc2c2 - q22)));
        end
      end else begin
        begin
          automatic v0_t v30 = ({in0[(32'(unsigned'(t.dut.u21.w8[(32'(unsigned'(l19)) % 17) +: 1])) % 66)], 16'hc6f, q22, 1'h1} & x20);
          v30 = ((|12'h81e) ? r14 : v30);
          r14[6:1] <= ($signed(q22) - (v30 ~^ 4'hf));
        end
      end
    end else if (((t.dut.u21.w8[4] >> 1) == 5'(l19))) begin
      r14 <= (m27 | q22);
      if ($signed((x20 > 1'sh1))) begin
        r14 <= 200'((~&((q22 >>> 5'(128'h167d8159873533e8de3781b31789cf48)) <<< 4'h8)));
        r14[(32'(unsigned'(33'h1f7a1f8e0)) % 9)] <= (m27 << {12'sh0, 3'sh7, E0_0});
        begin
          automatic int v31 = 32'sh6fa873c0;
          void'(tk15(E0_1, v31));
          v31 = (({32'h5cd64034, v31} <<< 55) & ((q24 <= 65'sh0) + (4'(r13[q24[105:105]]) inside {4'd1, [4'd0:4'd11], 4'b0011, 4'h0})));
          r14[1 +: 3] <= ({{v31, 13'd8191}, 6'd53, x20[x20[5:7]], in0[(32'(unsigned'(q24)) % 66)]} ^ ((q24[r14[8:2]] >> 2) - q22[16 +: 7]));
        end
      end
    end else begin
      casez (unsigned'(4'($signed((q26 * q24[50:32])))))
        4'b0?0?: begin
          if ((((^in0) ? 11'h83 : r12[in0[57:52]][1]) < 8'h1)) begin
            r14[(32'(unsigned'(14'sh2000)) % 7) +: 3] <= (r13[t.dut.u21.w8[15:15]] + 5'h1);
            r14[3:1] <= (14'((14'h2013 + t.dut.u21.w8[(32'(unsigned'(2'sh2)) % 17)])) inside {[14'd9666:14'd13154], 14'h2467});
          end else begin
            r14 <= ((t.dut.u21.w8 ^ q22) == (!8'sh1));
          end
          if ((|{2{(15'sh219e ~^ x20)}})) begin
            r14 <= ({(t.dut.u21.w8[4 +: 11] < x20), 12'd0, (14'd0 ^ 12'd3480)} ^ ($unsigned((q24 & x20)) ^ ({q24, 11'd0} >>> m27[t.dut.u21.w8[11:6]])));
            r14 <= (1'((((t.dut.u21.w8[6:1] != 0) ? r14[(32'(unsigned'(96'sh1f09b82a086c77974b5c636a)) % 9)] : q26[25 +: 1]) != (17'h1ffff >>> 5'(x20)))) > 8'd255);
            r14[0 +: 5] <= (!$signed($clog2(q22[2:1])));
          end
        end
        4'b?0?1: begin
          if ((~|(x20[0:3] * q26))) begin
            r14[8] <= (((~&tx18(r14)) >>> 1'h0) | (((|E0_1) ? (9'h100 ^ 2'd0) : {E0_1, r14[(32'(unsigned'(q24[m27[57:51]])) % 9)], m27[q22[23:18]]}) | ((~13'h1000) + (x20 <<< 8))));
            r14[q24[60:59] +: 6] <= ((!(l19 <= 16'h8000)) - ((3'd4 >> 5'sh1) ^ ((^3'd1) ? in1 : 7'h40)));
            r14 <= ((&r13[m27[56:56]]) ? 2'sd1 : (10'sd1 ~^ m27));
          end else begin
            r14[(32'(unsigned'(in1)) % 9)] <= (|(13'h1000 >>> 8));
            r14[0] <= tx18(1'h1);
            r14[2] <= (8'(8'(((1'h1 == 32'd4294967295) + (4'h8 | q22)))) inside {[8'd0:8'd75]});
          end
          if ((&((9'sh0 != 0) ? (1'd1 ~^ 16'h5591) : (8'd0 >>> 5'(q26))))) begin
            r14[2:1] <= {(~((q24 < in1) & (11'd800 ~^ r13[0]))), ({3{(5'd29 - 8'h80)}} ~^ {tx18(11'h1), t.dut.u21.w8[2:2], (4'h0 <<< 5), ((|7'h1) ? 15'h4a05 : 32'h80000000)})};
            r14[1:0] <= 16'hbf19;
            r14[2:1] <= {((~|4'd15) - (3'h1 | q26)), ((q22 != 0) ? x20 : m27)};
          end else if ((^m27[41:15])) begin
            r14 <= {2'h1, r14[5:0], t.dut.u21.w8};
          end
        end
        4'b0001, 4'b?10?: begin
          if ((|(tx18(q22[r14[6:2]]) - (2'sh0 + 6'h3f)))) begin
            r14[4] <= l19[5 +: 4];
            r14[1 +: 7] <= ((^m27) ? ((|((7'h0 + 7'h57) >> 5'(8'd128))) || (((q26 ^ r12[6][0]) ^ 65'(q22[29:10])) != 0)) : r14);
            r14[(32'(unsigned'(t.dut.u21.w8)) % 9)] <= (13'd3463 ^ m27);
          end else if (((8'(8'(q24)) inside {8'b01??????, 8'h91}) <= (q22[2:1] <= x20))) begin
            r14[6] <= q26;
          end
          begin
            automatic int v32 = 32'sh0;
            void'(tk15(E0_0, v32));
            r14[5:4] <= 32'((64'hc0a01f911ce1c939 >= 1'(v32)));
            r14 <= ((&(((|v32) ? r14[6:1] : in1) + (in1 <= in0[(32'(unsigned'(r12[56])) % 60) +: 7]))) ? ((|((&r12[q26[101:96]][q24[21:21]]) ? v32 : in1)) ? {3{tx18(r12[49][0])}} : ({t.dut.u21.w8, v32} & (v32 + v32))) : (((&v32) ? {q24[(32'(unsigned'(t.dut.u21.w8)) % 106) +: 23], q26[22:3], v32} : q22) & ($signed(10'h1) >>> 5'(13'd7099))));
            r14[4] <= ({q22, 14'h1, 4'h8, 129'h100000000000000000000000000000000} < (m27[44] % (q22 | 32'd1)));
          end
        end
      endcase
      if ((^$countones((11'd1911 | m27[10:3])))) begin
        for (int i33 = 0; i33 < 4; i33++) begin
          r14[3:0] <= (((32'({<<{i33}}) | 1'd0) - (12'h1 - q22)) ^ ((~&6'h3b) ^ (q26 ^ E0_0)));
          r14[i33 +: 3] <= (8'd255 !=? 8'b1100??11);
          r14[8:4] <= m27[28:18];
        end
        r14[7:5] <= 10'sh200;
      end else begin
        r14[(32'(unsigned'(q22[x20[3:7]])) % 9)] <= x20[1 +: 7];
      end
    end
    r14 <= t.dut.u21.w8;
    if ((((|l19) ? 13'h0 : 8'hff) >= (~14'sh1))) begin
      if ((|11'h400)) begin
        for (int i34 = 0; i34 < 3; i34++) begin
          r14 <= (unsigned'(8'(i34)) inside {8'b1?????1?, [8'd35:8'd178], 8'b??11101?});
          r14 <= i34;
        end
        r14 <= ((q24[111] - l19[(0) + 7 -: 8]) == {5{l19}});
      end else if ((&127'({11'sd1024, l19}))) begin
        r14[(32'(unsigned'(2'd2)) % 3) +: 7] <= (({l19} != (17'hebc7 - in1)) < q24);
      end else if ((|({8'h0, t.dut.u21.w8[(32'(unsigned'(t.dut.u21.w8[(32'(unsigned'(t.dut.u21.w8)) % 17)])) % 17)]} ^ (r12[l19[9:4]][0] - l19[(32'(unsigned'(10'hf3)) % 11) +: 7])))) begin
        for (int i35 = 0; i35 < 3; i35++) begin
          r14 <= ($clog2(tx18(r12[i35])) > (((i35 != 0) ? i35 : i35) >> 28));
          r14 <= ((l19[i35] ? 1'(q26) : (!in0)) | tx18(i35));
        end
        for (int i36 = 0; i36 < 9; i36++) begin
          r14[8:2] <= ((((l19 ^ in1) << 14) + ((t.dut.u21.w8[i36] >>> 5'(i36)) != ((|q26) ? 1'd0 : q22))) <= l19);
          r14 <= ($onehot0(((r12[i36] >> 1) + {t.dut.u21.w8, 15'h11d4, i36, i36})) ~^ ((((&E0_1) ? i36 : q22) >= (11'(q24[i36 +: 11]) inside {[11'd1836:11'd2043], [11'd275:11'd1841], [11'd1838:11'd1999]})) & (63'(l19) >> 5'(m27))));
        end
        if ((|{r13[q24[61:61]], E0_2, 72'sh1, x20[7:7]})) begin
          r14[5:2] <= ((tx18(t.dut.u21.w8[3:3]) != ({12'd1, E0_1} < (q26 - t.dut.u21.w8))) | 31'((t.dut.u21.w8 ^ 24'(l19))));
          r14[8] <= (1'h0 ? $onehot0(q24[46:25]) : {r14[7:4], t.dut.u21.w8[2:2], r13[m27[23:23]]});
        end else begin
          r14[(32'(unsigned'(16'he92e)) % 9)] <= '0;
          r14[(32'(unsigned'(x20[(1) + 5 -: 6])) % 9)] <= (({1'sh0, r12[0][m27[50:50]], 14'h0, q24[37:3]} + (4'sh0 != 5'sd16)) ~^ ((q24[103:64] & q22[10]) >= 12'(in0[15:2])));
        end
      end
      r14[0 +: 8] <= (r13 >> 0);
      if ((&(12'sd1 - q24[74:63]))) begin
        if (((14'(14'h3fff) inside {14'd0, 14'd1}) == (in0[51:25] != r12[r14[6:1]]))) begin
          r14 <= (q22[27:20] | in0[(32'(unsigned'(q24[q22[12:6]])) % 66)]);
          r14[5:2] <= (31'h1 <= (~^65'(r12[53])));
        end
        r14[(32'(unsigned'(64'hffffffffffffffff)) % 9)] <= (4'h6 + ((1'sd1 ^ 5'd16) ^ ((^129'h1ffffffffffffffffffffffffffffffff) ? 3'sh1 : 160'hffffffffffffffffffffffffffffffffffffffff)));
        r14[2] <= 24'(16'sh27be);
      end else begin
        if (((16'sh0 <= 5'h1) | (16'sh0 != x20[q26[124:122]]))) begin
          r14 <= (in0[61:36] + 8'h1);
          r14[(32'(unsigned'(9'h1)) % 5) +: 5] <= (((1'((r13 <= q24[(32'(unsigned'(r13)) % 103) +: 26])) inside {[1'd1:1'd1], 1'h0, 1'b1, [1'd0:1'd0]}) * (5'h1 >= ((&r13[r14[0:0]]) ? q26[in0[19:13]] : 16'h0))) ^ ($signed((8'hdb <= x20[0 +: 4])) < ((3'h1 << 9'h1ff) / ((14'h2000 >> 15'h3a64) | 14'd1))));
          r14[1 +: 4] <= ((((q26[124:113] + x20) >>> 5'(x20)) != 0) ? ((^{1'h1, 4'd4, x20, r14[1:1]}) ? {4{32'h6d8b9d11}} : {(160'hdf232af3a92d6552e0edbe786c64b5baf8620485 + 5'd12), x20}) : (100'sh8000000000000000000000000 & (!(m27[49:3] << 24))));
        end
        case (3'h0)
          3'd1: begin
            r14 <= q26;
            r14[6:5] <= '0;
            r14[4 +: 3] <= (q24[(38) + 33 -: 34] ^ $onehot0(r14));
          end
          3'd2, 3'd4, 3'd6: begin
            r14[8 +: 1] <= ({((m27[4 +: 4] != 0) ? q26[85:61] : l19[10:0]), (q26 != m27[l19[16:11]]), (m27 >>> 5'(m27))} >>> (q22[l19[13:9]] << 1));
          end
          3'd7: begin
            r14[0] <= ((x20[1:5] | q26[47 +: 32]) <= (11'h29d + 15'sd259));
          end
          default: begin
            r14 <= 24'((^((5'h10 / (m27 | 64'd1)) ~^ (100'h0 & r14[8:3]))));
            r14[8:7] <= (1'd1 - in0);
            r14[0 +: 9] <= ((7'h40 != 0) ? 13'sd8191 : q24);
          end
        endcase
        for (int i37 = 0; i37 < 9; i37++) begin
          r14[0:0] <= 24'(i37);
        end
      end
    end
  endtask
  assign oh = 32'(r13) ^ 32'(^r14) ^ 32'(l19) ^ 32'(x20) ^ 32'(q22) ^ 32'(t.dut.u21.w8) ^ 32'(q24) ^ 32'(q26) ^ 32'(m27);
  m0 u25 [3:0] (.clk(dclk), .rst_n(rst_n), .clk2(clk2), .in0(508'($signed(9'h96))), .in1(8'(($signed(6'd50) >>> r13[q22[29:29]]))), .in2(20'(7'd127)), .in3(16'((11'h1 ~^ 3'(q22)))), .in4(32'((l19[(32'(unsigned'(5'sh5)) % 17)] + {129'h1641a7ed3d749cbe9e75cb5939e4bce4, 24'hffffff}))), .oh(q26));
  assign o0 = (unsigned'($signed((14'(14'h0) inside {14'h2000}))) inside {[1'd1:1'd1], [1'd0:1'd0], 1'h1});
  always_ff @(posedge dclk) begin
    r13 <= ((|8'h2a) ? q26 : 14'h3fff);
    for (int i39 = 0; i39 < 4; i39++) begin
      r13 <= 8'(((^r13[q26[20:20]]) ? t.dut.u21.w8[i39] : i39));
      if ((|$signed(l19))) continue;
    end
    r13[l19[9:9]] <= e0_t'(4'((((^q26[101:69]) ? (l19[5:2] | l19[7:1]) : (9'h100 << r13[q26[49:49]])) <<< 5'($unsigned(q26)))));
  end
  assign x20[7:7] = (2'(2'h2) inside {[2'd2:2'd3], 2'h3, 2'b01, 2'h1});
  assign m28 = (24'sh98ccc3 | 10'h1a) ^ {57'h0, t.cyc[6:0]};
  always_ff @(posedge clk) begin
    dcnt <= dcnt + 1;
    dclk <= dcnt[1];
  end
  always_ff @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
      r14 <= '0;
    end else begin
      do38();
    end
  end
  for (genvar i = 0; i < 70; i++) begin : gb29
    bank #(i) u(.clk, .d(m28 * 64'(2 * i + 1)), .q(m28q[i]));
  end
  always_comb begin
    m27 = 0;
    foreach (m28q[i]) m27 = {m27[62:0], m27[63]} ^ m28q[i];
  end
  m0 #(.W(35)) u21 (
    .in3(63'((r13 + l19))),
    .clk2(1'b0),
    .oh(q22),
    .in0((((l19 ^ 7'h0) + (2'(2'h1) inside {[2'd1:2'd2]}))) & 127'h32758bb4d3cb0eb3c9c3335669c5c61b),
    .in1(8'sd1),
    .in4(((~|r13) ~^ 3'h1)),
    .in2(5'sh1f),
    .clk(dclk),
    .rst_n(rst_n));
  always_latch if (!clk) l19 = 7'h75;
  m0 u23 [6:3] (.clk(nclk), .rst_n(rst_n), .clk2(clk2), .in0(127'(((in1 % (r13[t.dut.u21.w8[1:1]] | 4'd1)) <= {r12[q22[5:0]][r14[6:6]], 6'h3f, 15'd31124}))), .in1(8'($unsigned((6'd3 - 7'sh4)))), .in2(5'({r13[1], r12[r14[7:2]][t.dut.u21.w8[3:3]], {q22, r13[0], in0[(32'(unsigned'(r12[52][x20[5:5]])) % 28) +: 39]}})), .in3(16'(($signed(x20[0:2]) | ((|r14) ? r13 : 5'd0)))), .in4(128'(x20)), .oh(q24));
  always @(clk) nclk = ~clk;
  assign o1 = E0_1;
  assign x20[2:6] = ((r13[in0[65:65]] & E0_2) - (13'd0 ==? 13'b?111?1011???0));
  assign x20[0:1] = in0;
  always_ff @(posedge clk) begin
    r12[q24[41:36]] <= (((^x20) ? ((^m27) || (^7'sh1)) : (in0[61:1] > x20)) ^ ((r14[(32'(unsigned'(9'h1)) % 6) +: 4] * r13) * (10'd0 > t.dut.u21.w8[1 +: 13])));
    if ((|$signed($signed(in0)))) begin
      r12[13] <= (15'sh83f > ((16'hde1b == m27) & {7'sh7a, q22[9], 16'h0, 16'd0}));
      begin
        automatic int v40 = 32'sd2147483648;
        void'(tk15(e0_t'(4'(tx18(6'sh10))), v40));
        r12[r14[5:0]] <= tx18(q22);
        r12 <= '{default:(v40 > q24)};
        r12 <= '{default:(($signed(v40) == {v40, 15'h1, v40, 6'h1}) >> 32'(q22 ** 3))};
      end
    end else begin
      r12 <= r12;
      priority case (1'({(q22[q24[23:19]] << 15'h2c0b), in1, 8'shff}))
        1'd1: begin
          r12[28] <= $signed($signed(((^q26[m27[37:31]]) ^ (|m27))));
          r12 <= r12;
          r12[5][q24[86:86]] <= e0_t'(4'(({in0[2:0], q26, (40'h1 ~^ 9'h100)} << 5'({2{l19}}))));
        end
        1'd0: begin
          r12[r14[6:1]] <= ({2{9'sh1ff}} > (m27 & 10'd512));
          r12[49] <= $countones(({64'h0, r12[r14[8:3]][0]} ^ ((q22[27:17] != 0) && (&q26))));
        end
        default: begin
          r12[x20[0:5]][0] <= E0_0;
          r12[31] <= ((l19[(2) + 9 -: 10] != 0) ? 3'h1 : r14[1:0]);
        end
      endcase
    end
    r12[l19[10:5]] <= $unsigned({(l19 == l19[12]), (&m27[27 +: 4]), (4'sd1 * 9'sd1)});
    r12[q26[108:103]] <= ({4{r13}} ^ (10'h109 ^ x20));
  end
endmodule
module t;
  logic clk = 0, rst_n = 0, clk2 = 0;
  int cyc = 0;
  localparam int W = 70;
  logic [63:0] s0 = 64'hb52325c78377881f, s1 = 64'hcba64dc40aaefae;
  function automatic logic [63:0] nx(input logic [63:0] v);
    v ^= v << 13; v ^= v >> 7; v ^= v << 17; return v;
  endfunction
  logic [65:0] in0 = 66'h38d7906774f93466a;
  v0_t in1 = 5'sh18;
  n0_t o0;
  e0_t o1;
  logic [31:0] oh;
  dut dut(.clk(clk), .rst_n(rst_n), .clk2(clk2), .in0(in0), .in1(in1), .o0(o0), .o1(o1), .oh(oh));
  always @(posedge clk) begin
    s0 <= nx(s0); s1 <= nx(s1 + 64'd1); cyc <= cyc + 1;
    if (s1[1 +: 2] == 0) in0 <= 66'({s0 >> 1 , s1 >> 12});
    in1 <= 5'(s0 >> 10);
  end
  initial begin
    for (int k = 0; k < 60; k++) begin
      #5 clk = 1; #2 rst_n = (k % 23) != 3;
      #1 $display("%0d %h %h %h", cyc, {o0}, {o1}, {oh}); #2 clk = 0;
      #3 $display("%0d %h %h %h", cyc, {o0}, {o1}, {oh});
    end
    $finish;
  end
endmodule
