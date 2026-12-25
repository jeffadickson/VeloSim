// random design, seed 88300019
package pk;
  typedef enum logic [0:0] {E0_0 = 1'h0, E0_1 = 1'h1} e0_t;
  typedef enum logic signed [2:0] {E1_0 = 3'sh1, E1_1 = 3'sh3} e1_t;
  typedef struct packed {logic [16:0] f0; logic f1; logic [11:0] f2;} s0_t;
  typedef struct packed {logic [16:0] f0; s0_t f1; s0_t f2;} s1_t;
  typedef struct packed {logic [5:0] hi; logic [1:0] lo;} h0_t;
  typedef struct packed {logic [15:0] hi; logic [47:0] lo;} h1_t;
  typedef union packed {logic [3:0][1:0] m0; h0_t m1; logic [7:0][0:0] m2; logic [7:0] m3;} n0_t;
  typedef union packed {logic [63:0] m0; logic [3:0][15:0] m1; logic [1:0][31:0] m2; h1_t m3;} n1_t;
  function automatic n0_t fn1(input n1_t a0, input logic signed [95:0] a1, input logic [7:0] a2);
    n0_t res = 31'(((|a2) ? 16'sh8000 : 1'h0));
    res.m3 = ((4'hf < a1) - (9'sd1 ^ 32'h92286e3d));
    res = a1[53 +: 1];
    return res;
  endfunction
  function automatic int tk2(input logic [7:0] a0, input logic signed [32:0] a1, input logic signed [2:0] a2, inout logic [32:2] z);
    z = ((9'h100 ^ 6'h0) ^ 200'(a0));
    z += ((7'h64 + a2) * ((&z[23:4]) ? 3'h4 : 1'd1));
    z[21] = ({10'h3b9, 15'h181, 12'h1} == $signed(3'd4));
    return 1;
  endfunction
endpackage
import pk::*;
interface i_m0;
  logic [32:1] r4;
  e0_t r5 = E0_1;
endinterface
module m0 #(parameter int W = 8) (input logic clk, input logic rst_n, input logic clk2,
  input int in0, input n0_t in1, input logic [0:3][7:0] in2,
  output logic [2:0][2:0] o0, output logic [3:2][2:0] o1, output s1_t o2, output logic [4:0] o3, output logic signed [2:25] o4, output logic [31:0] oh);
  i_m0 b3();
  logic [127:1] x18;
  logic [127:1] y19;
  logic [126:0] y20;
  logic [97:0] y22;
  logic [17:0] y23;
  logic [10:0] y24;
  logic [3:0][8:0] w25;
  logic [5:2][1:0] x28;
  logic [5:2][1:0] y29;
  logic [7:0] y30;
  logic y32;
  logic y33;
  logic rs = 1;
  wire arst;
  task automatic tk6(input int a0, input e0_t a1, inout logic [11:0] z);
    z = ((13'sh3c5 ==? 13'b0?0100???000?) + $signed(a1));
    begin
      automatic logic signed [63:0] v7 = (8'({10'hc3, 2'h0, 4'h0, a0}) ==? 8'b0?1011?0);
      if ((^((v7 + 5'sh1f) << 4'sd15))) begin
        v7 = 10'h29a;
      end else if ((~&(8'sh1 | 8'sh74))) begin
        v7 = ({((10'h0 != 0) ? 2'sd2 : 10'sh1), ((a0 + a0) | 2'd1)} == 2'sh1);
        v7[16] = '1;
      end
      z[(32'(unsigned'(13'd0)) % 9) +: 4] = (24'(24'h1) inside {[24'd3957675:24'd5785250], 24'h0, [24'd10879673:24'd11287162], 24'd3356982});
      casez (((unsigned'(8'(32'shdbc5758f)) inside {8'hff, [8'd98:8'd155], [8'd115:8'd207], 8'b001?1??1}) <= (9'h1 ~^ 12'd1650)))
        1'b?, 1'b?: begin
          z = 8'h69;
          z = (({5{2'h0}} - (10'd1023 - a0)) - ((1'sd1 ~^ 8'h80) ^ (a0 ^ 12'h800)));
        end
        1'b0: begin
          z[7:0] = {(((^12'd54) ? (unsigned'(8'(a0)) inside {8'b10??11?0, [8'd188:8'd250], 8'b1?0???0?}) : {4{a0}}) == 4'd15), ((a1 | a0) <<< 6'sh20), ((11'h589 <= 5'd29) >>> 5'(31'h40000000)), ((24'h0 ~^ v7[(32'(unsigned'(9'sd204)) % 64)]) ^ {8'd1, 11'd1792, 4'h8, 5'sd18})};
          z -= ((2'h3 <= z) ^ {z, a1});
          z[(32'(unsigned'(16'd1)) % 12)] = (((10'sh200 % (7'sh6b | 7'sd1)) != 0) ? ((5'h1 ~^ 16'h6317) + (15'h4000 - 5'd22)) : (|(v7[38:19] ==? 20'b1010101?1??0?1?111??)));
        end
        default: begin
          z = (^(((a0 | a1) & (1'h0 <= 127'h40000000000000000000000000000000)) - (16'((1'h1 ^ 16'sh1)) inside {16'b10??011110?010??, [16'd52235:16'd63093]})));
        end
      endcase
    end
  endtask
  function automatic n0_t fn8(input logic [2:13] a0);
    n0_t res = {(a0 - 2'sh1), a0[((32'(unsigned'(10'h1)) % 8) + 2) +: 5], 16'h9eee};
    for (int i9 = 2; i9 >= 0; i9--) begin
      priority case (5'(((|res.m2) ? (16'hc70f >> 1'sh1) : {10'd512, 1'h0, 15'h1, 8'hff})))
        5'd8, 5'd4: begin
          res.m0 = ((|4'h8) ? ((~&(66'sh2452c8d699c8e09bf - 16'd44872)) + (7'h7f & (unsigned'(2'sd0) inside {[2'd1:2'd3], [2'd1:2'd1], 2'b1?}))) : (((1'd1 <<< 2) ^ (14'(14'd15318) inside {14'd14956})) != 13'h1ff2));
        end
        5'd20, 5'd13, 5'd23: begin
          res.m0 = ((5'd31 >>> 3) - 10'd0);
          res.m3 = ((2'sh0 ^ 32'h11c8f385) != (14'h3fff !=? 14'b0011?1??????0?));
          res.m1.lo[(32'(unsigned'(a0)) % 2)] = {5{(((2'h0 & 16'd232) != 0) ? res : ((9'h0 < 31'h40000000) ==? 1'b0))}};
        end
        default: begin
          res.m2[(32'(unsigned'(4'shf)) % 8)] = {2'h0, 24'd8388608, 15'h0};
          res.m1 = '{hi:15'd1, lo:((5'(5'h1) inside {5'b??01?}) - ((9'h0 - 6'h39) <= (1'h0 != res)))};
        end
      endcase
      if ((|((&12'd2048) ? ((^res) ? 4'h0 : 10'sh3ff) : (1'h1 + 17'h16cb)))) begin
        res.m0 = (((i9 <<< 9) - 31'h40000000) ^ ((((|res.m1.lo) ? 10'h1 : 31'h1) | ((11'sh376 != 0) ? 4'h0 : a0)) + ((5'sd0 + 5'h1f) >> 5)));
      end
      if ((|4'sd8)) begin
        res.m2[(32'(unsigned'(13'd1984)) % 8)] = ((|(i9 % ((i9 <= 11'he9) | 1'd1))) > (((13'sh1 * i9) != $clog2(24'h50b3ac)) / ($signed(((&10'h0) ? 9'd256 : res)) | 9'sd1)));
        res = 2'd2;
      end else if ((&{4{(8'shae | 8'h1)}})) begin
        res = a0;
        res = ((|$unsigned((10'd139 - 9'sh126))) ~^ {3{((a0 != 0) ? (2'h2 + 2'sd0) : $signed(12'sd909))}});
      end else begin
        res.m2 = (12'd463 >= 11'sh1);
      end
    end
    res.m3 = 7'(a0);
    case (4'((128'hffffffffffffffffffffffffffffffff ^ a0[5:10])))
      4'd0, 4'd13: begin
        if ((&66'h0)) begin
          res = ((4'(4'd15) inside {[4'd14:4'd14]}) ~^ {2'h2, 17'sh0, 7'd35, 3'sd7});
          res.m3 = (~|(1'h1 | 9'h100));
        end
        res.m2 = ((((-a0) * {4'd1, 3'sh6}) & 6'h1) - 11'h400);
      end
      4'd6: begin
        for (int i10 = 0; i10 < 3; i10++) begin
          res.m0 = ($unsigned((32'd1509053753 + 1'h1)) ^ {4{(13'ha15 ~^ 1'h1)}});
          res.m1.lo = (-$clog2(((32'sd2851591451 >> 31) * (6'h37 * 11'sh1bb))));
          res = (12'sd411 !=? 12'b?0?1010?1011);
        end
        res.m1 = ((res.m1.lo + 2'h1) <= (12'd0 !=? 12'b10?10?0??0?1));
      end
      4'd9, 4'd7: begin
        priority case (3'(((3'h5 ^ 4'd1) - (1'h0 | 9'sd511))))
          3'd3: begin
            res.m0 = ((12'd3010 == 10'sh0) | (3'h0 - 6'sh3f));
            res.m0 = (32'd2147483648 - 13'sh1000);
            res.m1 = {{5{3'h2}}, (9'd256 >>> a0), 5'h19};
          end
          3'd0: begin
            res = {32'(17'sh6af8), (7'(a0) ^ (1'h1 & a0)), ((2'd0 ^ a0) <= (8'h0 < 15'sd10448)), (5'h1f ~^ (res.m2[(32'(unsigned'(7'sd119)) % 8)] & 3'd0))};
            res.m1 = (({(a0[2:2] | 12'd3995), 31'd1} | ((&a0) ? (2'sh3 != 16'd65535) : 5'h1)) >> 5'((~15'd10205)));
            res.m1 = {((160'h127180809d8f8136a6e227823e5d8514930cbf7 <<< 106) ^ (10'(10'h189) inside {10'b??10?010?1, [10'd915:10'd995], 10'b11?01?1???}))};
          end
          3'd7: begin
            res.m1.hi[2] = {9'sh100, 10'sh0, 3'h7};
            res.m1 = '{hi:{5{a0[((32'(unsigned'(12'd1)) % 12) + 2)]}}, lo:{2'd3, 14'h1116, a0}};
            res.m3 = ({3'h1, a0, a0, 4'sh1} <= (^4'sh2));
          end
          default: begin
            res = (((11'd715 << 9) / (9'sh100 | 9'sd1)) >>> 3);
            res.m2 = {(&res), {res.m0[0], (a0[12] + 17'h1bb7f), (res.m1.lo[0:0] + 4'h6)}, {3{15'h1}}};
            res.m0 = ((8'(31'd1653615326) ==? 8'b01001001) ? ($signed(1'h1) << 5'(a0)) : 2'd0);
          end
        endcase
      end
      4'd2: begin
        res = '1;
        if ((((5'h1 | 16'd60562) + (res.m0[(32'(unsigned'(13'h10c9)) % 4)][1:1] <<< 2)) != 0)) begin
          res = (8'sh0 * 2'sh2);
          res.m0[3] ^= 24'({a0, 15'h5bb0, 11'sh6aa});
          res.m1 = 1'(10'h9a);
        end else begin
          res = 7'h0;
          res = {res.m2, 1'h1};
        end
        res = {3{(10'h3ff - 2'sh2)}};
      end
      4'd12, 4'd14: begin
        res.m1 = '0;
      end
    endcase
    return res;
  endfunction
  function automatic e1_t fn11(input n1_t a0, input logic signed [8:0] a1, input logic [3:0] a2);
    e1_t res = E1_0;
    casez (3'(((13'sh1000 ~^ 11'd1431) - 2'h3)))
      3'b?10: begin
        for (int i12 = 2; i12 >= 0; i12--) begin
          res = E1_0;
          res = E1_1;
        end
      end
      3'b0?1, 3'b110: begin
        res = E1_0;
      end
      default: begin
        if ((12'({15'h0, 1'd1, a0, 6'h1}) != 0)) begin
          res = E1_1;
        end
        res = e1_t'(3'({100'($unsigned(a2[1:1])), ((^13'h1) ? 8'hce : a0.m1), ((2'sh3 + res) > (8'd64 & 1'h0))}));
        begin
          automatic n1_t v13 = (8'(6'sh28) + (7'sh14 - 4'hf));
          res = E1_0;
          res = e1_t'(3'(4'sh8));
        end
      end
    endcase
    case (unsigned'(4'(12'sh0))) inside
      4'b?11?: begin
        if (((|a1[((32'(unsigned'(15'h7fff)) % 8)) + 1 -: 2]) < a0)) begin
          res = E1_1;
        end else if ((|((14'h2000 ^ 32'shf8583b2e) ~^ (^a1)))) begin
          res = E1_0;
          res = E1_1;
        end else if ((|({1'sh1, 15'h4000, a2[(0) + 2 -: 3]} * (-32'hffffffff)))) begin
          res = e1_t'(3'(({2{(!(16'hffff > a0.m3))}} == ({2{12'd1}} - (~^((6'h1 != 0) ? 9'h10f : a0.m0))))));
          res = e1_t'(3'(4'(5'h1)));
          res = e1_t'(3'({(a2[(32'(unsigned'(4'sd12)) % 3) +: 2] !=? 2'b11), (&5'(a2[2:0])), ((res < a0) >>> 32'heb778112)}));
        end
        if ((((8'(8'(a0.m2[0])) inside {[8'd171:8'd243], [8'd54:8'd151], 8'b0??1???1, [8'd178:8'd231]}) | (1'sh1 + a1)) != 0)) begin
          res = e1_t'(3'((~|5'(a2[(1) + 2 -: 3]))));
        end else begin
          res = E1_0;
        end
        begin
          automatic n0_t v14 = {2{16'd0}};
          res = e1_t'(3'({v14, ((15'd0 != 0) ? (10'sd1023 & 10'h25c) : ((&3'sd7) || (res != 0))), a2[1], ((^12'sh1) ? 1'h1 : 6'h20)}));
          res = e1_t'(3'((unsigned'(8'($countones(((^31'd1768332773) ? 1'sh1 : 2'sh2)))) inside {[8'd95:8'd139], 8'b????0?0?, 8'b01????00})));
        end
      end
      4'b0010: begin
        if ((&((9'sh70 + 8'sh62) ^ 31'sd1))) begin
          res = e1_t'(3'($signed((9'h187 / (5'h3 | 5'd1)))));
          res = e1_t'(3'($countones((^((a1[5:3] < 5'h12) | $clog2(12'd1))))));
        end else begin
          res = e1_t'(3'(((10'sh355 >= $signed(1'sh1)) - res)));
          res = E1_0;
          res = e1_t'(3'({((^7'd64) ? (9'h106 ~^ a0) : $signed(5'h0)), {(10'sh3ff >> 7'h0), (3'd4 * 6'h3f), $unsigned(a0), 6'h20}, (a2[1 +: 2] & 9'sh1f2), $unsigned({2{1'sh1}})}));
        end
        res = e1_t'(3'((16'(24'sh800000) >>> 3'h6)));
      end
    endcase
    if ((&((14'sh1 != 0) ? {4'sh8, 11'hfe, 3'h5} : {4{res}}))) begin
      begin
        automatic n1_t v15 = ((16'h1 ^ 16'sh66eb) - (a2[1:0] >>> 5'(8'h1)));
        v15.m3 = {5{(~&((^9'hfd) ? (12'hee9 == 11'h1aa) : (v15.m2 % (5'h15 | 5'd1))))}};
        res = E1_0;
        res = E1_0;
        res = e1_t'(3'(11'h7ff));
      end
      unique case ((~&(4'h7 >>> 5'(8'd1))))
        1'd0, 1'd1: begin
          res = e1_t'(3'({((a1[4:4] ? 15'sh4000 : 6'h1) != (3'sh1 == 96'hc3b713ae38d09fb17b68fd11)), ((8'h1 | 2'sh1) + (11'sh31f <= 15'h73bf))}));
        end
      endcase
    end else if ((^{3{12'(12'd0 ** 3)}})) begin
      res = E1_0;
      for (int i16 = 0; i16 < 4; i16++) begin
        res = e1_t'(3'(16'sd32768));
        res = e1_t'(3'(((((6'sh39 == 14'sh2000) >>> 5'(8'sha2)) >= $signed({3{16'sd1}})) ^ (~^((16'd34841 + a2[0:0]) * $clog2(12'h800))))));
      end
    end else if ((|{14'h3d6b, (a2[(32'(unsigned'(65'h93fedfed1e3347d8)) % 4)] - 13'd4096), a1})) begin
      if ((($signed(1'h1) & ((a0 != 0) ? 9'sh1ff : 3'd1)) != 0)) begin
        res = e1_t'(3'(($signed(12'sd2048) <= (2'h0 ~^ 3'sd3))));
      end
      if ((1'h1 - (2'(2'h0) inside {2'b??, [2'd2:2'd3], [2'd0:2'd0]}))) begin
        res = E1_0;
        res = e1_t'(3'($signed(4'(8'shc3))));
        res = E1_1;
      end else begin
        res = e1_t'(3'({3{a1[6:0]}}));
        res = E1_1;
      end
    end
    return res;
  endfunction
  function automatic logic signed [7:0] co17(input logic signed [127:0] a0, input logic [7:0] a1, input logic signed [127:0] a2);
    logic signed [127:0] m[logic [7:0]];
    logic [7:0] k;
    logic signed [7:0] z = 8'sh1;
    for (int i = 0; i < 6; i++) m[(i * 37 + a1) % 50] = 128'(((|7'h40) ? a2[38] : 13'h1fff));
    if (m.exists(a1 % 50)) m.delete(a1 % 50);
    m[7] = a2;
    if (m.first(k)) do
      z = (z << 1) ^ m[k];
    while (m.next(k));
    z = z ^ m.num();
    return z;
  endfunction
  logic [2:13] kv35 = 12'd1;
  localparam n0_t K34 = fn8(12'd1);
  initial #1 if (K34 !== fn8(kv35)) $display("CONST %m.K34");
  logic [2:13] kv37 = '0;
  localparam n0_t K36 = fn8('0);
  initial #1 if (K36 !== fn8(kv37)) $display("CONST %m.K36");
  n1_t kv39 = 64'h1;
  logic signed [8:0] kv40 = 9'shb2;
  logic [3:0] kv41 = 4'hc;
  localparam e1_t K38 = fn11(64'h1, 9'shb2, 4'hc);
  initial #1 if (K38 !== fn11(kv39, kv40, kv41)) $display("CONST %m.K38");
  n1_t kv43 = '0;
  logic signed [8:0] kv44 = 9'sh64;
  logic [3:0] kv45 = 4'h6;
  localparam e1_t K42 = fn11('0, 9'sh64, 4'h6);
  initial #1 if (K42 !== fn11(kv43, kv44, kv45)) $display("CONST %m.K42");
  assign x18[127:117] = ((32'h0 ^ y23) != {2{4'd15}});
  assign x18[116:99] = (15'd21911 - in1.m2[y22[92:90]]);
  assign y30 = ~x28;
  assign o0 = ((y19[107 +: 11] | x28[(x18[82:81] + 2)][y19[80:80]]) | ((w25 | b3.r4[27]) + (x18 ^ in0)));
  always @(negedge clk) begin
    if ($signed((b3.r5 << 1))) begin
      b3.r5 <= #1 b3.r5;
    end
  end
  assign arst = !(rst_n && rs);
  assign oh = 32'(b3.r4) ^ 32'(b3.r5) ^ 32'(^x18) ^ 32'(y19) ^ 32'(w25) ^ 32'(x28) ^ 32'(y29);
  assign y24 = y19[127:117];
  always_comb begin
    x28[3] = {((y32 - y32) + 9'(3'h4)), (8'(x18) !=? 8'b10011?00), (in1 & 1'd1), {b3.r4, (b3.r5 > b3.r5), $signed(11'sh400)}};
  end
  assign y33 = x28[5][1];
  assign y22 = y19[98:1];
  assign y29 = ~y30;
  assign y23 = x18[116:99];
  always_ff @(posedge clk or negedge rst_n) if (!rst_n) rs <= 0; else rs <= 1;
  assign o1 = b3.r5;
  assign x18[98:1] = $signed(9'h0);
  assign y32 = x28[5][0];
  assign o2 = {2{(5'(in2) | $signed(in1.m0[0]))}};
  assign o3 = (($unsigned(in0) >> w25[x18[28:27]]) >>> (4'h1 >>> 9'h47));
  assign x28[4] = (4'hf | 16'd0);
  assign y19 = ~y20;
  always_ff @(posedge clk) begin
    if (arst) begin
      b3.r4 <= #1 32'hf3fedc52;
    end else begin
      b3.r4 <= #1 (y19[((32'(unsigned'((1'h1 ^ x18))) % 127) + 1)] >= $signed((~^8'd248)));
    end
  end
  assign x28[5][0] = x18;
  assign o4 = ((|w25) ? ((15'h2ae2 + y19[((32'(unsigned'(y29[(b3.r4[5:4] + 2)][x18[121:121]])) % 127) + 1)]) >= (in0 / (2'h1 | 2'd1))) : ((b3.r5 != E1_0) - (x28[(y19[66:65] + 2)] + 13'sd8036)));
  case (W)
    34, 35: begin : gb26
      assign w25 = b3.r4;
    end
    default: begin : gb27
      always_comb w25 = ((&in1) ? 4'(y19[((32'(unsigned'(5'h1f)) % 93)) + 35 -: 35]) : (in2[y19[77:76]][6:6] ? in1 : 6'h26));
    end
  endcase
  assign x28[2] = {((x18 >>> 5'h17) <<< 5'(x18[((32'(unsigned'(y32)) % 93) + 1) +: 35])), (5'sh7 - x28[3])};
  assign x28[5][1] = 72'({9'd325, x28[3][y32], 16'hffff, 200'hc00753d9f153919da649409c98c15f52bf3e1aca2ac0d02d84});
  assign y20 = ~x18;
endmodule
interface i_m1;
  logic signed [70-1:0] r47 = 8'h73;
  logic signed [128:0] r48;
  logic [6:0] r49 = '0;
  logic signed [5:21] r51;
endinterface
module m1 #(parameter int W = 70) (input logic clk, input logic rst_n, input logic clk2,
  input n1_t in0, input logic signed [W-1:0] in1, input logic [4:2] in2, input n1_t in3,
  output logic [5:8][7:0] o0, output logic signed [0:0] o1, output n1_t o2 [8], output logic [31:0] oh);
  i_m1 b46();
  logic [7:1] r50 = 7'h76;
  logic k52;
  n1_t k53 = 64'h1;
  logic dclk = 0;
  logic [1:0] dcnt = 0;
  logic [2:0][2:0] q55;
  logic [3:2][2:0] q56;
  s1_t q57;
  logic [41:0] q58;
  logic signed [2:25] q59;
  logic [21:0] q60;
  logic [9:0] q61;
  logic [2:0][2:0] q63;
  logic [3:2][2:0] q64;
  s1_t q65;
  logic [16:0] q66;
  logic signed [2:25] q67;
  logic [41:0] q68;
  logic [2:0][2:0] q70;
  logic [3:2][2:0] q71;
  s1_t q72;
  logic [4:0] q73;
  logic [127:0] q74;
  logic [31:0] q75;
  logic [2:0][2:0] q77;
  logic [3:2][2:0] q78;
  s1_t q79;
  logic [4:0] q80;
  logic signed [2:25] q81;
  logic [31:0] q82;
  logic signed [24:1] x83;
  logic signed [62:0] x84;
  logic signed [62:0] y85;
  logic signed [62:0] y88;
  logic [62:0] y89;
  logic [29:0] y91;
  logic [32:0] y92;
  n1_t l93 = 64'h7331ad58b34362c1;
  n1_t w94;
  logic signed [104:5] c95;
  function automatic void do97();
    c95 = q77[(32'(unsigned'(q70[(32'(unsigned'(y85[52:35])) % 3)][(q75[12:12]) + 1 -: 2])) % 3)];
    c95 = (-((100'h1 + q81[3:4]) > (16'd8703 % (q57 | 77'd1))));
    for (int i96 = 2; i96 >= 0; i96--) begin
      c95[37:20] = (u54.x18[((32'(unsigned'($signed((r50 == i96)))) % 127) + 1)] <<< (x83[5:3] ^ {x84[i96 +: 22], 8'h7c, c95[27:16], i96}));
      c95[100:83] = {2{({i96, x84, c95[((32'(unsigned'(i96)) % 100) + 5)]} - b46.r51)}};
      c95 = $onehot0(y85[3:1]);
    end
    case (5'ha)
      5'd18, 5'd12: begin
        c95[((32'(unsigned'(y88)) % 84) + 5) +: 17] = (17'sd65536 * q80[(32'(unsigned'(1'sd1)) % 5) +: 1]);
        c95[43:33] = (7'({(&w94), (y85[8:3] >>> 5'(8'h0))}) inside {7'b????10?, 7'h22});
      end
      default: begin
        c95[((32'(unsigned'(6'h20)) % 89) + 5) +: 12] = {q66[6:4], (1'(k52) inside {1'h1}), (in1 | 16'h1)};
        c95[((32'(unsigned'(u54.y29)) % 100) + 5)] = ($unsigned(2'h2) < ((w94 != 0) && (&c95)));
      end
    endcase
  endfunction
  assign q68[5:0] = ((u54.x18 - 6'h29) - (unsigned'(8'(b46.r47)) inside {8'b1??1?0??}));
  always_comb begin
    x84[62:33] = ((|2'h3) ? {2{b46.r47[27:23]}} : $signed(b46.r47));
  end
  assign q58[41:41] = ((r50 == 9'h7f) >= 1'(8'sh80));
  assign k52 = '0;
  always_ff @(posedge dclk) begin
    if ((|(k52 ? 16'shffff : k52))) begin
      b46.r47 <= #1 {(8'sd128 << 5'(x84)), 16'sd0};
    end
  end
  assign y92 = y88[32:0];
  always_ff @(posedge clk) begin
    if ((1'(b46.r49) <<< 1)) begin
      r50 <= #1 (unsigned'($signed((12'h800 - 16'hffff))) inside {[16'd12893:16'd14918], 16'b01?0?00?1?01?0?0, 16'hf078});
    end
  end
  assign x83[5:1] = (66'h108b91798507b373a <<< 54);
  assign oh = 32'(b46.r47) ^ 32'(^b46.r48) ^ 32'(^b46.r49) ^ 32'(r50) ^ 32'(b46.r51) ^ 32'(^k52) ^ 32'(k53) ^ 32'(q55) ^ 32'(q56) ^ 32'(q57) ^ 32'(q58) ^ 32'(q59) ^ 32'(q60) ^ 32'(q61) ^ 32'(^u54.x18) ^ 32'(u54.x28) ^ 32'(u54.y29) ^ 32'(q63) ^ 32'(^q64) ^ 32'(q65) ^ 32'(q66) ^ 32'(q67) ^ 32'(q68) ^ 32'(q70) ^ 32'(q71) ^ 32'(q72) ^ 32'(^q73) ^ 32'(^q74) ^ 32'(^q75) ^ 32'(q77) ^ 32'(q78) ^ 32'(^q79) ^ 32'(q80) ^ 32'(^q81) ^ 32'(q82) ^ 32'(u76.x18) ^ 32'(x83) ^ 32'(^x84) ^ 32'(^y85) ^ 32'(y88) ^ 32'(l93) ^ 32'(w94) ^ 32'(c95);
  always_ff @(posedge clk) begin
    b46.r49 <= #1 ($countones((|q75)) ~^ r50[6:3]);
    if ((|(((|16'd0) ? 5'h1 : q58) ^ 65'(k52)))) begin
      b46.r51 <= #1 (((|q70[2][2:0]) ? 6'sh22 : (E0_1 < c95[77])) == ((unsigned'(8'(x84)) inside {8'h80}) > {u54.x28[(b46.r48[24:23] + 2)], q70[(32'(unsigned'(y85)) % 3)][1:1], 4'h0, y85}));
    end
  end
  assign x83[21:9] = (72'((q79.f1.f2 != x83[24:22])) | ((q79.f0 == in0.m3.lo[33 +: 11]) | (~^u54.x28[(q67[14:15] + 2)][1:0])));
  assign q58[8:0] = $unsigned(b46.r48);
  always @(negedge clk or negedge rst_n) begin
    if (!rst_n) begin
      b46.r48 <= #1 '0;
    end else begin
      if ((11'd2047 < ((|b46.r51) ? 15'h7fff : q63))) begin
        b46.r48 <= #1 (!({5{q59[((32'(unsigned'(x84[10])) % 24) + 2)]}} | (q61 & u76.x18)));
      end
    end
  end
  assign y85 = x84;
  m0 u62 (
    .o3(q66[7:0]),
    .clk(clk),
    .in2(q59),
    .oh(q68[36:6]),
    .clk2(clk2),
    .in0(((b46.r49[b46.r49[5:4] +: 4] * q61) & b46.r47[(32'(unsigned'(b46.r48[54 +: 20])) % 70)])),
    .o4(q67),
    .o2(q65),
    .in1(u54.x18),
    .o1(q64),
    .o0(q63),
    .rst_n(rst_n));
  assign x83[24:22] = (q81[8:10] ^ {{3{13'sd1766}}, ((^32'h36e1da70) ? 9'sh5d : 2'sd2), q82[q68[6:2]], q79});
  assign o1 = (((4'h3 * 8'h0) !=? 8'b1?00101?) >= $onehot($signed(8'sd128)));
  always_comb begin
    do97();
  end
  assign q66[16:8] = {q61[5], 13'h3eb};
  assign y89 = {<<{x84}};
  assign o2 = '{((|7'sd106) ? (x84[1:0] - u54.x28[(q80[3:2] + 2)][1:0]) : (16'h12f9 == w94.m3)), ((5'h10 != 0) ? {1'sh1, k52, y88} : 5'(x84)), ((^15'd29017) ? (b46.r51 / (k53.m0[(32'(unsigned'(6'h1)) % 51) +: 14] | 14'd1)) : (l93 >= q61[4:1])), ((q59 != 0) ? (24'habfb63 - y85) : {w94.m2, q72, 4'sd1, q79.f2.f0}), ((y85 > 14'd1) <= $signed(in2)), ((^q73[(32'(unsigned'(y88[48:22])) % 5)]) <= {b46.r49[5:0], 6'd30}), (y85[(32'(unsigned'(l93)) % 63) +: 1] - (8'(8'(l93)) inside {8'b0?1?????, 8'hba, [8'd75:8'd178]})), (|{q71[(y85[54:54] + 2)][1:1], 7'sh1})};
  m0 #(.W(11)) u69 (
    .clk2(1'b0),
    .clk(clk),
    .rst_n(rst_n),
    .in2(32'h0),
    .o2(q72),
    .in0(($signed(2'h2) ==? 2'b11)),
    .o3(q73),
    .o4(q74),
    .in1(({in3.m1, q66} ^ (q64 + q68[(32'(unsigned'(q66[12:10])) % 42)]))),
    .o0(q70),
    .o1(q71),
    .oh(q75));
  assign x84[32:0] = ((&b46.r47) + $countones(11'h7ff));
  always_latch if (clk) l93 = {(~q55[(32'(unsigned'(u76.x18)) % 3)]), (16'(9'hfb) > $unsigned(9'h1ff)), (15'sh1 >>> 5'(y85)), (q74 == {in0, q67[15:22]})};
  assign o0 = k53;
  m0 u76 (
    .in0(200'($signed(8'sd128))),
    .clk2(clk2),
    .o4(q81),
    .o2(q79),
    .in2(((q71[(q73[2:2] + 2)][0:0] ? q72.f0 : b46.r47) & (q72.f1.f0[(32'(unsigned'(13'd1)) % 17)] <<< 5'(65'h4f4fa7b679ac5d8d)))),
    .clk(1'b0),
    .rst_n(rst_n),
    .o1(q78),
    .o3(q80),
    .in1($signed(((^b46.r49) ? in3.m0[43] : 3'd4))),
    .oh(q82),
    .o0(q77));
  assign y91 = y85[62:33];
  always_ff @(posedge clk) begin
    dcnt <= dcnt + 1;
    dclk <= dcnt[1];
  end
  assign y88 = {<<{y89}};
  assign w94 = ((u76.x18 - y88) ^ $clog2(q73));
  assign x83[8:6] = (&q80[k52 +: 4]);
  assign q68[41:37] = ((^15'd281) ? u54.y29[(b46.r51[7:8] + 2)][0:0] : $signed(q55));
  m0 u54 (
    .clk(clk),
    .o4(q59),
    .o2(q57),
    .o1(q56),
    .rst_n(rst_n),
    .oh({q60, q61}),
    .o3(q58[40:9]),
    .in1(8'h2d),
    .o0(q55),
    .in0((&(3'd6 - 12'h800))),
    .clk2(clk2),
    .in2(({r50[((32'(unsigned'(16'd52278)) % 7) + 1)], 1'h1, k53.m3.lo, 10'h1} >>> 58)));
endmodule
module m2 #(parameter int W = 16) (input logic clk, input logic rst_n, input logic clk2,
  input logic signed [2:0] in0, input logic [8:0] in1 [4], input logic [7:0][8:0] in2,
  output logic o0, output n0_t o1, output logic [1:0][7:0] o2 [16], output logic [2:5][6:0] o3, output n0_t o4, output logic [31:0] oh);
  logic [7:0][35:0] r98 = 288'hc27400e4d072c39a4965215e8764b7883aa372f946a52c1b21bb4f32de93ebfb1b3a7c5b;
  logic [1:4][3:0] r99 = '0;
  logic dclk = 0;
  logic [1:0] dcnt = 0;
  n1_t c106;
  logic [5:8][7:0] q108;
  logic signed [0:0] q109;
  n1_t q110 [8];
  e1_t q111;
  logic [5:8][7:0] q113;
  logic signed [0:0] q114;
  n1_t q115 [8];
  logic [34:0] q116;
  logic [5:8][7:0] q118;
  logic signed [0:0] q119;
  n1_t q120 [8];
  logic [41:2] q121;
  logic [5:8][7:0] q123;
  logic signed [0:0] q124;
  n1_t q125 [9:2];
  e1_t q126;
  logic [2:0][2:0] q128;
  logic [3:2][2:0] q129;
  s1_t q130;
  logic [62:0] q131;
  logic signed [2:25] q132;
  logic [31:0] q133;
  logic [2:0][2:0] q135;
  logic [3:2][2:0] q136;
  s1_t q137;
  logic [14:0] q138;
  logic signed [2:25] q139;
  logic [6:0] q140;
  logic [9:0] q141;
  logic signed [11:0] c142;
  logic [5:8][7:0] q152;
  logic signed [0:0] q153;
  n1_t q154 [8];
  logic [31:0] q155;
  task automatic tk100(input logic signed [0:0] a0, output longint z);
    z = ((15'h7fff ^ 1'sh1) <= (1'sh0 != 7'sd127));
    if ((|((11'd1024 + 4'd8) | {13'sh1fff, 14'sh385c, z, 12'hfff}))) begin
      z |= $clog2((^9'd84));
    end else begin
      if ((5'(z) != 0)) begin
        z = 1'(((9'(9'd256 ** 1) < (10'h200 >= 4'd15)) - ((|1'd1) == (2'sh1 - z))));
      end
      z = '0;
    end
    for (int i101 = 0; i101 < 3; i101++) begin
      for (int i102 = 0; i102 < 3; i102++) begin
        z = (a0 * 16'h7118);
      end
      z = (14'h3fff * a0);
    end
    z = '0;
  endtask
  task automatic tk103(input e1_t a0, output n0_t z);
    z = {a0, 9'h1ff, (-1'sd0)};
    for (int i104 = 3; i104 >= 0; i104--) begin
      unique case (((10'sh3ff != 0) ? (5'd31 - a0) : ((16'd1 != 0) ? 4'h8 : 6'sd0)))
        6'd58, 6'd22: begin
          z = $signed(1'sh1);
          z.m1 = '{hi:{5{(unsigned'(a0) inside {3'h1, 3'b??1, 3'b10?, [3'd7:3'd7]})}}, lo:(65'sh0 >>> 1'sh1)};
          z.m3 = $signed(z.m3);
        end
        6'd39, 6'd13, 6'd31: begin
          z.m3 = (((z.m2[(32'(unsigned'(160'hbd2d82970b00e475295513dbbcbe0c960bf76bb9)) % 8)] ? a0 : z.m1) + {4{10'd1023}}) ^ 17'((a0 >> 6'sh3f)));
          z.m3 = (2'sh1 + z.m3[2:0]);
          z.m1 = a0;
        end
        6'd42: begin
          z.m2 = {8'h85, i104, z, 6'd1};
          z.m1 = ((9'd204 | (7'd71 <= 16'she5e)) ^ (((^i104) ? 1'd1 : a0) % ({i104, 12'h800, 4'h8} | 48'd1)));
          z = 16'sh0;
        end
        6'd50: begin
          z.m3[i104] = ((&7'h3d) ? 4'h4 : 1'd0);
          z = 31'sh40000000;
        end
        default: begin
          z.m1 = (9'd511 * z);
          z = '1;
          z.m2 = {14'sd16383, 11'd441, a0};
        end
      endcase
      if (((unsigned'(8'(i104)) inside {8'h1, 8'h87}) > {31'h19b163d1, 5'sh1, i104, z})) begin
        z = ({12'sd563, 7'sd0, 16'd0} & {((&3'h4) ? i104 : i104), 1'(6'h1)});
        z.m3[(32'(unsigned'(z)) % 8)] = 1'(1'h1);
      end else if (((((^16'd16789) ? 14'h0 : 12'sd1) | (|a0)) != 0)) begin
        z.m2 = ($unsigned(10'sd21) ^ ((&i104) ? 1'h1 : 4'sh8));
        z.m1 = (8'sh1 - a0);
      end
      casez (((^3'h0) ? (&z.m2) : a0))
        3'b???: begin
          z.m1.hi[0 +: 6] = {({(2'h0 >>> 2), (a0 < i104)} ^ {40'shec314c691e, (i104 < 4'sd8)}), (~&{4{1'd1}})};
          z.m0 = 14'h1;
          z.m1.lo = (({3'(a0 ** 1), 4'sh3, 12'sh7f4, a0} | ((a0 ^ 5'd1) != (z.m2 ^ 15'h3f8c))) ^ ((!64'(z)) >>> (z < 2'd2)));
        end
        3'b?10, 3'b?1?: begin
          z = (1'h1 ^ z);
        end
        3'b1?0, 3'b???: begin
          z.m2[i104] = (((z.m0[i104] ^ 2'd1) + (z + a0)) ^ {64'sh8000000000000000, a0, (8'(8'h1) inside {8'h8b, 8'h1, [8'd98:8'd155]})});
          z.m1 = 3'({12'sh59a, 63'h776ed34fd918d57});
        end
        3'b111: begin
          z.m0 = ((a0 != 0) ? $signed(6'd1) : ((a0 != 0) ? z : 12'h383));
          z = $onehot0(16'd46894);
          z.m0 = 4'(({z.m0, 13'h1000} * 14'd1832));
        end
        3'b0?0: begin
          z.m1 = 130'((i104 - ((|4'h0) ? 6'h11 : 2'h0)));
        end
        default: begin
          z = {11'sh400, 2'h0, 32'h15e596cf, z};
        end
      endcase
    end
  endtask
  function automatic int tx105(input logic [23:0] a0);
    string s, u;
    int h = 7;
    s = $sformatf("%h", a0);
    if (s < "5") s = {s, "<"};
    u.itoa(s.len()); s = {u, s};
    s = {2{s}};
    foreach (s[i]) h = h * 31 + s[i];
    return h;
  endfunction
  m1 #(.W(73)) u117 (
    .o2(q120),
    .in2(3'h5),
    .o1(q119),
    .clk(clk),
    .in0((~|11'd378)),
    .rst_n(rst_n),
    .in1((((&14'h0) ? r98[5] : c106.m3) != (E0_0 | in2))),
    .in3(64'h149fb3d39ca8dac8),
    .o0(q118),
    .clk2(clk2),
    .oh(q121[37:6]));
  initial begin
    #4;
    u122.k53 = '0;
    #320;
    u122.k53 = 64'hffffffffffffffff;
  end
  assign o3 = {(10'h1 * 9'shd3), c142[q141[0:0] +: 11], (r98[q141[6:4]] <<< 8'sh0), 16'(12'h84c)};
  assign oh = 32'(r98) ^ 32'(r99) ^ 32'(c106) ^ 32'(q108) ^ 32'(q109) ^ 32'(q111) ^ 32'(^q113) ^ 32'(q114) ^ 32'(^q116) ^ 32'(u112.q77) ^ 32'(u112.b46.r51) ^ 32'(u112.q70) ^ 32'(q118) ^ 32'(q119) ^ 32'(q121) ^ 32'(q123) ^ 32'(q124) ^ 32'(q126) ^ 32'(q128) ^ 32'(q129) ^ 32'(q130) ^ 32'(^q131) ^ 32'(q132) ^ 32'(q133) ^ 32'(q135) ^ 32'(q136) ^ 32'(q137) ^ 32'(q138) ^ 32'(q139) ^ 32'(q140) ^ 32'(q141) ^ 32'(u134.b3.r5) ^ 32'(c142) ^ 32'(q152) ^ 32'(q153) ^ 32'(q155) ^ 32'(^u151.u54.y29);
  assign o2 = '{{3{(~&10'h200)}}, (((^q121) ? 65'h1 : 3'sd2) <= (40'h1 + q115[c142[7:5]].m3)), '1, ((&7'h40) / (q113 | 32'd1)), 16'((q154[in0[2:0]].m3 / (3'h7 | 3'd1))), ((14'h3fff ^ 3'h0) > 16'(13'h1000)), ((q111 != 8'h0) + (11'h2d9 > q124)), (((^u151.u54.y29[(q138[12:11] + 2)]) ? q153 : 3'h7) == (7'd1 ~^ 8'hff)), (130'(q153) + (8'hff >>> 5)), (5'h10 >>> 1), ((in0[(32'(unsigned'(q152[8][6:2])) % 3)] ? 5'd10 : c142[0:0]) * {14'h37ba, q155, q125[3].m3}), ((32'h0 >>> 5'(16'd44254)) > {q108[8][1:0], q131, 8'hff}), ($unsigned(u151.u54.y29) >>> q114), {12'she39, 16'h27cd, 14'd4413}, ({q124, q120[q133[16:14]], 12'shfff} ^ (in1[q138[2:1]][6:4] !=? 3'b010)), ((8'h0 ~^ 14'h0) <<< 14)};
  assign o0 = (((q152[(q140[6:5] + 5)][q155[9:7]] ? q131 : 5'h15) | 3'(q138)) + {5'sh1d, (1'h1 << 2), 10'h1, q154[q116[23:21]].m1});
  m1 #(.W(72)) u112 (
    .in0(((^16'd32768) ? {2{c106}} : (32'h7e82aadb ^ r99[(in0[1:0] + 1)]))),
    .in2(in1[in0[1:0]][1:1]),
    .o0(q113),
    .rst_n(rst_n),
    .o1(q114),
    .clk2(clk2),
    .in1(8'h78),
    .oh(q116[31:0]),
    .in3(r98[in0[2:0]][(32'(unsigned'(24'(1'h1))) % 36)]),
    .o2(q115),
    .clk(clk));
  assign o1 = (-($countones(in2[in0[2:0]][(32'(unsigned'(q154[in0[2:0]].m3.hi)) % 9)]) + (q111 >>> 5'(u112.b46.r51))));
  assign q116[34:32] = ((1'd0 * 14'h1580) | (8'sh1 ^ in2));
  assign q121[5:2] = {(1'h0 * 16'd32768), in0, (7'sh4a >>> 6)};
  assign q138[0:0] = $countones((in1[q132[13:14]] + 10'h3ff));
  always_comb begin
    c142 = c106.m1;
    unique case (((|q110[1].m2[q140[1:1]]) != (24'h1 ^ 8'sd255)))
      1'd0, 1'd1: begin
        begin
          automatic int i143 = 0;
          repeat (12) begin
            c142[(32'(unsigned'(i143)) % 12)] ^= ((^q128[2]) ? (q140[0:0] / (i143 | 32'sd1)) : (i143 ^ i143));
            i143++;
          end
        end
        c142[q114[0:0] +: 11] = {q109, 12'hde, q121};
      end
    endcase
    unique case (2'(((16'h8000 ^ q132[11:14]) + 2'h0)))
      2'd2: begin
        for (int i144 = 0; i144 < 12; i144++) begin
          c142[(32'(unsigned'(i144)) % 12)] = i144;
        end
        for (int i145 = 0; i145 < 3; i145++) begin
          c142[1:0] = {4{q140}};
          c142 = ((in0[i145] > q126) + (q120[q132[21:23]].m3.lo[i145 +: 3] ^ 13'sd0));
          c142[i145 +: 4] = (i145 < (q125[(i145 + 2)].m3 ^ i145));
        end
        c142 = (((q140 & 14'hf25) >= (!q133)) * {q139, {2{16'sh7ee1}}, {5{q118}}, (9'd1 - 12'd2048)});
      end
      2'd0: begin
        if ((5'((q126 != 5'h0)) != 0)) begin
          c142[2:0] = (((&q133) ? 12'(q128) : 7'sd22) <<< (17'h10000 ~^ 65'sh14e3884bab0690115));
          c142 = '0;
        end else begin
          c142[11:8] = q110[in0[2:0]];
          c142[8:8] = (in2[in0[2:0]] > (1'd0 ^ 9'sh1c6));
          c142[5 +: 5] = (~&(7'((q136[3][(32'(unsigned'(q114)) % 3)] % (q140 | 7'd1))) inside {7'h64, 7'b??1????}));
        end
      end
      2'd3: begin
        begin
          automatic n0_t v146 = 8'h1;
          tk103(E1_1, v146);
          v146.m0 = ((v146.m1.lo[q131[55:55]] >= u134.b3.r5) ? 5'sd0 : ((E1_0 <= u134.b3.r5) ~^ q110[q121[38:36]].m0[3:2]));
          c142[0:0] = (v146 != q137.f2);
        end
        priority case (5'({6'h1, 8'hff}))
          5'd11, 5'd25, 5'd3: begin
            c142 = (&(u134.b3.r5 & q139));
          end
          5'd4: begin
            c142[11] = (1'({<<{q124}}) | 1'd0);
            c142[2] = (((unsigned'(8'(32'sh1)) inside {8'h80, 8'b????110?, 8'd1, 8'b?0?001??}) >>> 5'(32'sh0)) ? (((~c106.m3.lo[14:2]) + q124) ~^ q137.f0[14:8]) : (u134.b3.r5 <<< (3'sh4 == q109)));
          end
          default: begin
            c142 = $unsigned(8'd255);
            c142[1:1] = ({127'h0, q115[q132[16:18]]} | ((q131 ^ 16'd2786) <= u112.b46.r51[20:21]));
          end
        endcase
        if ((|((15'h1965 & u134.b3.r5) * {q123, r98[q132[22:24]]}))) begin
          c142 = $onehot0((r99 ^ in1[q121[17:16]][(32'(unsigned'(q109)) % 9)]));
          c142[10:2] = ((q130 + ((r99[3][q116[20:19]] <<< 5'(13'sh1)) & ((q141[(q114[0:0]) + 8 -: 9] != 0) ? r99 : q123))) + {u112.q77[(32'(unsigned'(q123[(q133[10:9] + 5)])) % 3)][q124[0:0] +: 2], {4{(8'(8'(q137)) inside {8'h3b})}}, $onehot0(6'h24), ((u134.b3.r5 ^ q118[(q131[56:55] + 5)][q132[22:24]]) ^ (1'sh1 ^ q139))});
          c142[(32'(unsigned'(u112.q77)) % 12)] = ((q141 ^ 15'sh7fff) ^ (q138[10] & 11'h1));
        end else begin
          c142 = (40'h1 | (6'd25 + q110[q121[6:4]]));
          c142[11:4] = (((|q110[7].m1) ? (9'h12b > q128[(32'(unsigned'(8'd67)) % 3)][(2) + 0 -: 1]) : ((&11'h2f2) ? 2'h1 : q116[(32'(unsigned'(q139[(7) + 5 -: 4])) % 7) +: 29])) >>> 5'({12'h800, q141}));
        end
      end
      2'd1: begin
        c142[u112.b46.r51[8:8] +: 11] = (q120[q131[12:10]].m1[q116[3:2]] | u112.q77[(32'(unsigned'(u134.b3.r5)) % 3)][0 +: 3]);
        begin
          automatic int i147 = 0;
          while (i147 < 4) begin
            c142[(32'(unsigned'(q138)) % 9) +: 4] = (22'(q139[((32'(unsigned'(q140)) % 3)) + 23 -: 22]) inside {22'h30e49e, 22'h0});
            i147++;
          end
        end
        for (int i148 = 0; i148 < 12; i148++) begin
          c142 = q131;
          c142 = (^(u134.b3.r5 >>> 5'(c106.m2)));
        end
      end
      default: begin
        c142[(32'(unsigned'(14'd11473)) % 7) +: 6] = $onehot(q139[9:12]);
        if ((((^2'h3) ? {4{q114}} : (q124 + q136[3])) != 0)) begin
          c142[8:3] = ((q115[1].m2 ^ q139) + (^E1_1));
        end else begin
          c142 |= (17'(r99[(q139[8:9] + 1)][1:0]) % ((1'sh1 | q129[(q116[3:3] + 2)]) | 3'd1));
        end
        c142[(32'(unsigned'(q130)) % 12)] = $unsigned(((q124 != 15'd19727) >>> 1));
      end
    endcase
    for (int i149 = 3; i149 >= 0; i149--) begin
      if ((&({q140[((32'(unsigned'(in2[i149][2:0])) % 3)) + 4 -: 5], q120[u112.b46.r51[8:10]]} | (8'sh80 < u134.b3.r5)))) begin
        c142 = '0;
        c142[i149 +: 7] = (q125[(i149 + 2)].m2 * i149);
        c142[i149] = ((i149 != 0) ? ((|i149) ? i149 : i149) : (i149 + 127'sh1));
      end else if ((^((i149 >> 5'(q120[0].m0)) ^ (q139[2:17] >>> 6)))) begin
        c142[7:1] = (((15'(q138) inside {15'b?0?????01011?1?, 15'b????01?0?0???1?, 15'b?1001???1?1?0?0}) | (i149 - i149)) <= q118);
      end
      c142[2:1] = (i149 | (~((&i149) ? ((|i149) ? q139[5:16] : q138[2:0]) : {q133[i149], i149})));
    end
    if ((|((11'd1 + 12'h0) << 5'(q120[4].m3)))) begin
      if ((|((^q115[2].m1) ? 4'sd15 : q140[2:1]))) begin
        c142 = (~&q138);
      end else if ((|31'((^q135)))) begin
        c142[0 +: 12] = (13'h0 << 8);
        c142[0 +: 12] = '1;
        c142[(32'(unsigned'(q137)) % 12)] += ((|q132[14:22]) ? 16'(9'sh172) : (10'h65 - c106.m3));
      end
      case (4'(((10'h200 * q139[((32'(unsigned'(14'h10d3)) % 24) + 2)]) ~^ 17'(3'sh6))))
        4'd11, 4'd6: begin
          c142 = ((^q108) ? {8'sd88, 16'sd10514, 12'd1416} : (q138[13 +: 1] <<< q140[(32'(unsigned'(q140[1:1])) % 7)]));
          c142[(32'(unsigned'(q119)) % 12)] = (~^4'sh8);
          c142 = 129'sh1;
        end
        4'd7: begin
          c142[3:1] = (((q110[u112.b46.r51[8:10]] ~^ q109) != 0) ? {5{((^q137) ? 6'd13 : 4'hc)}} : ((&7'h1) != (q138 ~^ q132)));
        end
        4'd13, 4'd5: begin
          c142[9] = ((&q140) ? 4'h1 : 33'sh1fb1fe411);
          c142 = {((u112.b46.r51 != 0) ? (13'haba << 1) : ((^q111) ? 13'h1 : r99[3]))};
          c142 = {(15'((q138 & 6'd45)) inside {15'b11???01???01?0?, 15'b0??0???01?011?1, [15'd9298:15'd10037], [15'd30025:15'd30681]}), {5'h1f, u134.b3.r5, q121, 2'sd1}, u112.q70[(32'(unsigned'(q137.f1.f0[3:1])) % 3)][0:0], {9'h0, q128}};
        end
        4'd14: begin
          c142 = {((~|u134.b3.r5) ~^ (q114 / (q139[((32'(unsigned'(11'd985)) % 24) + 2)] | 1'd1))), (127'(q108[7][(4) + 3 -: 4]) - {q124, q120[0].m0, q137.f1.f1}), q141};
        end
        4'd10: begin
          c142 = $signed($signed(15'd0));
          c142[3:1] = (((16'd42549 / (q139 | 24'sd1)) ~^ (1'(u134.b3.r5) inside {1'h0})) / ((~((|16'sh0) || u134.b3.r5)) | 1'd1));
        end
        default: begin
          c142 = {q139, q135};
          c142 = 65'h156b5d6bc282d442d;
          c142[9 +: 2] = ((4'd0 / (q140[((32'(unsigned'(12'shdf5)) % 5)) + 2 -: 3] | 3'd1)) != (q139[((32'(unsigned'(q108[(q132[16:17] + 5)][q140[4:2]])) % 15) + 2) +: 10] - q138[11:6]));
        end
      endcase
    end else begin
      begin
        automatic logic [31:0] v150 = (-(~|in1[q133[2:1]]));
        c142 = ({5{$signed((u112.q77[(32'(unsigned'(in1[in0[2:1]])) % 3)][(32'(unsigned'(q125[(u112.b46.r51[7:9] + 2)])) % 3)] * v150))}} - ((&(q139 << 5'(q138[(in0[1:0]) + 11 -: 12]))) ? (8'(8'(129'(q137))) inside {[8'd5:8'd228]}) : v150[20:15]));
        c142 = ((((10'sh1 ==? 10'b1??0000???) & v150) + u112.q77) - ((8'(8'((q133[17] ? v150 : q137))) inside {8'd0, [8'd106:8'd185], 8'd22}) < {v150[20], (u112.q70[(32'(unsigned'(q140[5:3])) % 3)] | q128), (v150 < q123[6])}));
      end
      if (((q121[25:17] ^ (unsigned'(16'sd28891) inside {[16'd63263:16'd63643], [16'd14351:16'd46851]})) != 0)) begin
        c142 = ((3'sh1 > 24'shb4a8ae) | (9'h1 >>> 1'h0));
        c142[2:2] = (~|($onehot(16'sd1) ? {q126, 8'sh80, {u134.b3.r5, 3'h3, q137}, (q140 ^ 8'd188)} : (~^(q139 > q139[((32'(unsigned'(13'h0)) % 24) + 2)]))));
      end
      case (3'(16'h6d85)) inside
        3'b100: begin
          c142[(32'(unsigned'(q138)) % 6) +: 7] = (~^u134.b3.r5);
          c142 = (($clog2((q141 * q141[3:0])) | {u134.b3.r5, (c106 + q123[(q141[3:2] + 5)][q138[12:10]]), 16'(q126)}) ^ $signed((2'(q126) > {3{14'sh287d}})));
        end
        3'b?01, 3'b1?1: begin
          c142[0 +: 12] = '0;
          c142 = ((10'd932 == (9'sd256 + 72'h1)) < ((14'h10f6 <= 31'h6e668a37) > (q120[4].m1[q121[33:32]][3] ? 7'h40 : 1'sh1)));
        end
        3'b?11: begin
          c142[(32'(unsigned'(q126)) % 12)] = '0;
          c142[(32'(unsigned'(q140)) % 10) +: 3] = (((~^q110[5].m1[q140[5:4]]) - (q137 <= 12'sh110)) + {1'd1, 32'd0});
          c142[(32'(unsigned'(9'd372)) % 9) +: 4] = q136;
        end
        3'b101, 3'b??1: begin
          c142 = {3'h4, u134.b3.r5};
          c142 = (q125[(q133[23:21] + 2)] | q124);
        end
      endcase
    end
  end
  m1 u122 (
    .in2((r99[(in0[2:1] + 1)][0:0] - in2)),
    .in3({(in0 >> 0), (96'he88ad743c259eb6bd1419e6a | in0[0])}),
    .oh(q126),
    .in1(8'd51),
    .in0((r98 + {in2[in0[2:0]][8:7], in0})),
    .clk(clk),
    .o0(q123),
    .rst_n(rst_n),
    .clk2(1'b0),
    .o1(q124),
    .o2(q125));
  initial begin
    #224;
    u112.k53 = 64'h1;
    u112.k53 = 64'h0;
    u112.k53 = '0;
    #40;
    u112.k53 = '0;
    u112.k53 = 64'h0;
  end
  m0 #(.W(9)) u127 (
    .o4(q132),
    .in2({7'sh1}),
    .in1((r98 - (r98[in0[2:0]][(32'(unsigned'(8'h2a)) % 36)] <= c106))),
    .o2(q130),
    .rst_n(rst_n),
    .o3(q131),
    .in0(32'shde855519),
    .oh(q133),
    .clk2(clk2),
    .o1(q129),
    .o0(q128),
    .clk(clk));
  always_ff @(posedge clk) begin
    dcnt <= dcnt + 1;
    dclk <= dcnt[1];
  end
  assign q138[14:6] = $unsigned(12'h800);
  always @(posedge dclk) begin
    r98 <= #1 (1'sd1 ? ({r98[(32'(unsigned'(14'sh3704)) % 8)][10:4]} <= (r98 ^ 1'sh0)) : (1'd1 ? {r98[(32'(unsigned'(15'h7037)) % 8)][5], 3'd4, 15'h7c06, 8'd151} : (16'sd43693 - r99)));
  end
  m0 u134 (
    .o0(q135),
    .in2(32'd2154560274),
    .clk2(clk2),
    .o4(q139),
    .o1(q136),
    .o3(q138[5:1]),
    .in0('0),
    .in1('0),
    .clk(clk),
    .oh({q140, q141}),
    .rst_n(rst_n),
    .o2(q137));
  initial begin
    u117.k53 = 64'h1;
  end
  always_ff @(posedge clk) begin
    r99 <= #1 r98;
  end
  m1 #(.W(76)) u151 (
    .in0(((8'd209 - q132[((32'(unsigned'(8'sd123)) % 24) + 2)]) ^ (q138 != 11'sh400))),
    .oh(q155),
    .clk2(clk2),
    .in1(((11'h7ff % (q137 | 77'd1)) << 58)),
    .in3((9'(14'h1) != (12'sh81d <= q130))),
    .o0(q152),
    .rst_n(rst_n),
    .o2(q154),
    .o1(q153),
    .clk(clk),
    .in2(3'h2));
  always_comb begin
    c106 = 4'h8;
    if (($signed({in1[2][2], in2[in0[2:0]][8], r99[(in0[2:1] + 1)], in0}) != 0)) begin
      c106.m3 = '{hi:$signed(6'd0), lo:(in2 == in2[in0[2:0]][0:0])};
      c106 = '0;
      c106 = 3'(in0);
    end else if ((|{in0, 5'sh14})) begin
      c106.m3 = (((^13'h1000) ? (14'sh0 <<< r99[(in0[1:0] + 1)][(32'(unsigned'(r99)) % 3) +: 2]) : (^11'd1893)) < {(in1[2][8] & 5'sh3), (|in2), 13'h0});
      c106.m1[0] = in2[in0[2:0]];
    end
  end
  m1 #(.W(75)) u107 (
    .oh(q111),
    .in0(({8'hd5, in2[in0[2:0]]} + 1'd0)),
    .clk2(clk2),
    .in3(64'h1),
    .o2(q110),
    .o0(q108),
    .rst_n(rst_n),
    .in1(({31'h40000000, 4'sd6} - (7'sh0 - in0[2:0]))),
    .o1(q109),
    .clk(clk),
    .in2('0));
  initial begin
    u107.k53 = '0;
  end
  assign q121[41:38] = (~^(^r98));
  assign o4 = ((~^8'(q113[(q131[11:10] + 5)][q131[40:38]])) !=? 1'b1);
endmodule
module dut #(parameter int W = 33) (input logic clk, input logic rst_n, input logic clk2,
  input n1_t in0, input e1_t in1 [16], input logic [W-1:0] in2, input logic [23:0] in3,
  output n0_t o0, output logic [0:3][1:0] o1, output n0_t o2, output n0_t o3, output logic [31:0] oh);
  logic signed [0:0] r156;
  logic signed [31:0] r157;
  n1_t r158 = 64'h8000000000000000;
  logic signed [127:0] r159;
  logic [1:3][1:0] r160 = 6'd18;
  n0_t k167 = '0;
  logic signed [4:0] k168 = 5'sh1a;
  logic q171;
  n0_t q172;
  logic [1:0][7:0] q173 [16];
  logic [2:5][6:0] q174;
  n0_t q175;
  logic [31:0] q176;
  logic q178;
  n0_t q179;
  logic [1:0][7:0] q180 [16];
  logic [2:5][6:0] q181;
  n0_t q182;
  logic [31:0] q183;
  logic q185;
  n0_t q186;
  logic [1:0][7:0] q187 [16];
  logic [2:5][6:0] q188;
  n0_t q189;
  e1_t q190;
  e1_t c191;
  logic [2:0][2:0] q194;
  logic [3:2][2:0] q195;
  s1_t q196;
  logic [4:0] q197;
  logic [31:0] q198;
  logic signed [0:0] q199;
  logic [5:8][7:0] q201;
  logic signed [0:0] q202;
  n1_t q203 [7:0];
  logic [28:0] q204;
  logic [2:0] q205;
  logic [5:8][7:0] q207;
  e0_t q208;
  n1_t q209 [8];
  logic [31:0] q210;
  logic gen_l = 0;
  wire gclk;
  function automatic logic signed [4:0] fn161(input logic [0:31] a0, input logic [2:0][6:0] a1, input n0_t a2);
    logic signed [4:0] res = $unsigned((13'h1000 << 5'h1f));
    for (int i162 = 0; i162 < 5; i162++) begin
      res[i162] = ((^((9'd256 & a0) <<< 5'(10'sh1b1))) ? {(16'hfb85 >>> 10), ((1'sh1 ? a1 : res) < (5'd5 > 4'sh0)), (33'sh1ffffffff | i162)} : (($countones(3'h0) | (12'd0 >> 1)) | (7'(17'h1bcfe) + res)));
      for (int i163 = 2; i163 >= 0; i163--) begin
        res = (24'h1c8b27 != 11'h400);
        res = {((7'sh60 + 6'h35) | 5'h1f), ({17'h1ffff, 15'h7fff, a0} + {16'd53929, 16'h5f92, 9'sh3b}), (({res, res, 6'h0} - (a1[i163][i163] <<< a1)) >> 13)};
        res[i162 +: 1] = (~&17'd21659);
      end
      res[i162] = (12'd1 !=? 12'b1?00?0??0101);
    end
    priority case (4'(((8'(8'h0) inside {8'b?11101??}) + (a0 + 6'h3f))))
      4'd8, 4'd4, 4'd12: begin
        res[3] = {3{{4{(14'sh3fff * a2)}}}};
      end
    endcase
    res = (7'sh7f > 16'h8000);
    if (((2'sh2 * 32'sd1510955499) <= $unsigned(9'h100))) return 1'sh0;
    return res;
  endfunction
  function automatic n0_t fn164(input logic [0:4][2:0] a0);
    n0_t res = ((in2 + a0) - (5'h1f + in2[19:12]));
    begin
      automatic int i165 = 0;
      while (i165 < 3) begin
        res = ((&((in2[(32'(unsigned'(in2)) % 26) +: 8] != 0) ? in2[i165] : in2)) ? ((res.m3[5:1] >>> 0) ^ (a0 != in2)) : ({i165, in2, a0} < {res.m2[in2[3:1]], res.m3, in2}));
        i165++;
      end
    end
    case (2'(({2{7'd126}} | (a0[(32'(unsigned'(in2[(32'(unsigned'(in2)) % 33)])) % 5)][(32'(unsigned'(in2[(32'(unsigned'(in2)) % 33)])) % 3)] ^ E0_0))))
      2'd0, 2'd3: begin
        for (int i166 = 3; i166 >= 0; i166--) begin
          res.m1 = in2[i166];
          res.m2 = {res.m1.lo, 5'h1f};
        end
      end
      2'd1: begin
        res.m3 = (((^in2) ? res.m2 : in2) & (a0[(32'(unsigned'(in2[28:20])) % 5)] - res));
        res.m0[in2[14:13]] = (in2[(32'(unsigned'(12'sh0)) % 33)] - ((|5'sh0) ? in2 : in2));
        if ((^{4'h5, (1'(in2[(32'(unsigned'(a0)) % 33)]) inside {1'h0, 1'h0, 1'h1}), res.m2, (12'h0 <= res)})) begin
          res = in2[31:14];
          res.m2 = res.m0;
        end else if ((^((in2 * a0) * $countones(8'd173)))) begin
          res = ((|a0) ? 31'(in2[10:6]) : 2'(in2));
        end
      end
    endcase
    return res;
  endfunction
  function automatic int tx169(input logic signed [30:0] a0);
    string s, u;
    int h = 7;
    s = $sformatf("%b", a0);
    h = s.atohex();
    for (int i = 0; i < s.len(); i++) h = h * 31 + int'(s.getc(i));
    return h;
  endfunction
  task automatic do211();
    if ((13'sd4805 == 12'sh8b9)) begin
      r160 <= #1 ((|(16'h8000 >>> 2'sh2)) ? ((8'(r159) ==? 8'b111?1???) ~^ {q197[(32'(unsigned'(q196)) % 3) +: 3], 13'h1000}) : ((in0.m2[q197[4:4]] >>> 5'(15'd0)) >>> 4));
      if ((|((^q197[(32'(unsigned'(q199)) % 5)]) | {r160, q195[(r159[66:66] + 2)], r160[((32'(unsigned'(11'd1773)) % 3) + 1)]}))) begin
        r157 <= #1 ((q196 != 0) ? 2'sd0 : q195);
      end
      r159 <= #1 ((13'sd4096 != 0) ? (2'h3 >>> k168) : 16'(q199));
    end
  endtask
  task automatic do212();
    if ((^k168)) begin
      if ((&{32'sd4294967295, q199, in1[r159[88:85]], 1'sh0})) begin
        r158 <= #1 (!{2'sh0, q198});
      end
    end
  endtask
  task automatic do213();
    if ((&(k168 >>> k167))) begin
      if (((32'sd3835462348 * 8'h0) <= (in0 >>> 40))) begin
        r156 <= #1 {k168, in0, (in0 / (5'h1f | 5'd1))};
      end
    end
  endtask
  logic [0:31] kv215 = 32'h0;
  logic [2:0][6:0] kv216 = 21'd1048576;
  n0_t kv217 = 8'd1;
  localparam logic signed [4:0] K214 = fn161(32'h0, 21'd1048576, 8'd1);
  initial #1 if (K214 !== fn161(kv215, kv216, kv217)) $display("CONST %m.K214");
  logic [0:31] kv219 = '0;
  logic [2:0][6:0] kv220 = 21'd1;
  n0_t kv221 = 8'd189;
  localparam logic signed [4:0] K218 = fn161('0, 21'd1, 8'd189);
  initial #1 if (K218 !== fn161(kv219, kv220, kv221)) $display("CONST %m.K218");
  assign gclk = clk & gen_l;
  always @(posedge gclk or negedge rst_n) begin
    if (!rst_n) begin
      r158 <= #1 '0;
    end else begin
      do212();
    end
  end
  always_comb begin
    c191 = q190;
    if ((^{q187[k168[3:0]][0][7:1], (16'h1 / (q179 | 8'd1)), (q189 + 5'd1)})) begin
      for (int i192 = 0; i192 < 3; i192++) begin
        c191 = e1_t'(3'((!(((|c191) ? c191 : (k167 ==? 8'b000?1??0)) <= (((^i192) ? q172.m2 : q179) | {i192, i192, q187[i192], i192})))));
      end
    end else begin
      c191 = e1_t'(3'($signed($signed(((16'd45112 + q188) << 10'd1022)))));
      c191 = E1_1;
      if ((8'((8'd24 << 6)) inside {[8'd162:8'd177], [8'd219:8'd254]})) begin
        c191 = E1_1;
        c191 = E1_1;
      end else if ((&((12'shc88 >>> 1) >>> c191))) begin
        c191 = e1_t'(3'((r158.m3 - q189.m2[1])));
        c191 = e1_t'(3'($onehot((-16'sh1))));
        c191 = E1_1;
      end else begin
        c191 = q190;
        c191 = c191;
      end
    end
  end
  assign o2 = in1[r159[126:123]];
  always_latch if (!clk) gen_l = (((8'd255 + q204[0:0]) - (q208 | 7'h5f)) != 0);
  m2 #(.W(25)) u170 (
    .in0(((|5'h1f) ? {2{10'sh200}} : (16'd1 >>> 2))),
    .o2(q173),
    .o3(q174),
    .o4(q175),
    .clk2(clk2),
    .in1('{$signed(1'sd1), $signed(6'sd32), (8'h19 <= 3'h4), (r157[15:2] - r160[1])}),
    .o1(q172),
    .rst_n(rst_n),
    .clk(clk),
    .oh(q176),
    .in2(5'((66'h3ffffffffffffffff * r158))),
    .o0(q171));
  initial begin
    #144;
    u206.k53 = 64'hffffffffffffffff;
    #80;
    u206.k53 = '0;
    u206.k53 = 64'h0;
  end
  assign q198[31:31] = ((16'sh0 ^ r160[3]) >= $signed(in1[in3[19:16]]));
  assign q198[6:0] = 24'((^k168));
  m1 u200 (
    .rst_n(rst_n),
    .in2('0),
    .oh({q204, q205}),
    .in1({4'h0, in1[q197[3:0]], q199, 127'(q199)}),
    .clk2(clk2),
    .o1(q202),
    .in3(({2'sd3, 9'h13a, 14'sh1} | {2{q199}})),
    .in0(10'h200),
    .clk(clk),
    .o2(q203),
    .o0(q201));
  assign oh = 32'(r156) ^ 32'(r157) ^ 32'(r158) ^ 32'(r159) ^ 32'(r160) ^ 32'(k167) ^ 32'(k168) ^ 32'(q171) ^ 32'(q172) ^ 32'(q174) ^ 32'(q175) ^ 32'(q176) ^ 32'(q178) ^ 32'(q179) ^ 32'(^q181) ^ 32'(q182) ^ 32'(q183) ^ 32'(q185) ^ 32'(q186) ^ 32'(q188) ^ 32'(q189) ^ 32'(q190) ^ 32'(c191) ^ 32'(q194) ^ 32'(q195) ^ 32'(q196) ^ 32'(^q197) ^ 32'(q198) ^ 32'(q199) ^ 32'(^q201) ^ 32'(q202) ^ 32'(q204) ^ 32'(q205) ^ 32'(q207) ^ 32'(^q208) ^ 32'(q210);
  initial begin
    #134;
    k167 = '0;
  end
  initial begin
    #354;
    k167 = '0;
  end
  assign o0 = (((^10'd733) ? (q208 | 12'h800) : (8'(q172.m2) inside {8'b?1?0?1?1, 8'h1, 8'd122})) - ((in2 - 7'd127) >> 24));
  initial begin
    u206.k53 = 64'h1;
  end
  m1 #(.W(72)) u206 (
    .in0((q198 % (((&24'h1) ? k167.m2 : 13'sh1000) | 13'd1))),
    .clk(clk),
    .rst_n(rst_n),
    .o2(q209),
    .oh(q210),
    .clk2(clk2),
    .o1(q208),
    .in2(((8'(8'(r158)) inside {[8'd220:8'd238], 8'hff}) - ((^4'sd3) ? r156 : 11'sd1098))),
    .in3('0),
    .o0(q207),
    .in1(({q195[2][0:0], 16'd61309} < (7'd1 == q197[1:1]))));
  m2 #(.W(23)) u177 (
    .in0(3'sd4),
    .in2((&(r157[6 +: 17] <<< 5'sh1e))),
    .clk2(clk2),
    .in1('{(14'd1 >>> 5'(11'sd2047)), (r160[((32'(unsigned'(1'd1)) % 3) + 1)] % (31'd2147483647 | 31'd1)), (in0 + 4'sha), (12'shfff - 12'h3e7)}),
    .oh(q183),
    .o0(q178),
    .rst_n(rst_n),
    .o1(q179),
    .clk(clk),
    .o4(q182),
    .o3(q181),
    .o2(q180));
  always_ff @(negedge clk or negedge rst_n) begin
    if (!rst_n) begin
      r156 <= #1 1'sh1;
    end else begin
      do213();
    end
  end
  assign o1 = k168;
  always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
      r160 <= #1 6'h3e;
      r157 <= #1 32'sd1;
      r159 <= #1 '0;
    end else begin
      do211();
    end
  end
  assign o3 = 10'sd512;
  m2 u184 (
    .o4(q189),
    .o2(q187),
    .o3(q188),
    .clk(clk),
    .o1(q186),
    .in1('{(13'd8191 / (k168 | 5'sd1)), (1'h1 == r156), {11'h7ff, in1[r159[72:69]]}, {2{12'd721}}}),
    .in2(((16'd55848 ^ 10'd0) | (32'sh939828f1 + r157))),
    .o0(q185),
    .rst_n(rst_n),
    .oh(q190),
    .clk2(clk2),
    .in0(r158.m1[in2[21:20]][7]));
  m0 #(.W(12)) u193 (
    .in2(((|r157[16:2]) || (15'h7fff != 0))),
    .clk(clk),
    .in0(((k167.m1.hi[2:1] / (in1[in3[12:9]] | 3'sd1)) < (12'h1 | r159[in3[14:8]]))),
    .in1(($countones(r158.m0[r159[81:76]]) + {r158, 11'sh21a, r157})),
    .o4(q198[30:7]),
    .o2(q196),
    .o3(q197),
    .oh(q199),
    .o0(q194),
    .clk2(clk2),
    .o1(q195),
    .rst_n(rst_n));
endmodule
module t;
  logic clk = 0, rst_n = 1, clk2 = 0;
  int cyc = 0;
  localparam int W = 33;
  logic [63:0] s0 = 64'h80a172d6ebe9b501, s1 = 64'hcb3f430817aae592;
  function automatic logic [63:0] nx(input logic [63:0] v);
    v ^= v << 13; v ^= v >> 7; v ^= v << 17; return v;
  endfunction
  n1_t in0 = 64'h8000000000000000;
  e1_t in1 [16] = '{default:E1_1};
  logic [W-1:0] in2 = '0;
  logic [23:0] in3 = '0;
  n0_t o0;
  logic [0:3][1:0] o1;
  n0_t o2;
  n0_t o3;
  logic [31:0] oh;
  dut dut(.clk(clk), .rst_n(rst_n), .clk2(clk2), .in0(in0), .in1(in1), .in2(in2), .in3(in3), .o0(o0), .o1(o1), .o2(o2), .o3(o3), .oh(oh));
  initial begin
    #64;
    t.dut.k168[4:1] = t.dut.k168[4:1] + 4'h9;
    t.dut.k168 = '0;
    t.dut.k168 = t.dut.k168 ^ 5'h1;
    t.dut.k167 = 8'd255;
    t.dut.k167 = 8'hf2;
    #80;
    t.dut.k167 = '0;
    t.dut.k167 = 8'd255;
  end
  initial begin
    t.dut.k168[4:1] = 4'hf;
  end
  initial begin
    t.dut.k167 = '0;
  end
  initial begin
    t.dut.k168[0:0] = 1'h1;
  end
  always @(posedge clk) begin
    s0 <= nx(s0); s1 <= nx(s1 + 64'd1); cyc <= cyc + 1;
    if (s1[1 +: 2] == 0) in0 <= 64'(s0 >> 1);
    if (s1[10 +: 2] == 0) in1[0] <= e1_t'(3'(s0 >> 10));
    if (s1[15 +: 2] == 0) in1[1] <= e1_t'(3'(s0 >> 15));
    if (s1[20 +: 2] == 0) in1[2] <= e1_t'(3'(s0 >> 20));
    if (s1[25 +: 2] == 0) in1[3] <= e1_t'(3'(s0 >> 2));
    in1[4] <= e1_t'(3'(s0 >> 7));
    if (s1[35 +: 2] == 0) in1[5] <= e1_t'(3'(s0 >> 12));
    in1[6] <= e1_t'(3'(s0 >> 17));
    in1[7] <= e1_t'(3'(s0 >> 22));
    in1[8] <= e1_t'(3'(s0 >> 4));
    in1[9] <= e1_t'(3'(s0 >> 9));
    in1[10] <= e1_t'(3'(s0 >> 14));
    in1[11] <= e1_t'(3'(s0 >> 19));
    if (s1[10 +: 2] == 0) in1[12] <= e1_t'(3'(s0 >> 1));
    in1[13] <= e1_t'(3'(s0 >> 6));
    if (s1[20 +: 2] == 0) in1[14] <= e1_t'(3'(s0 >> 11));
    if (s1[25 +: 2] == 0) in1[15] <= e1_t'(3'(s0 >> 16));
    if (s1[19 +: 2] == 0) in2 <= 33'(s0 >> 19);
    if (s1[28 +: 2] == 0) in3 <= 24'(s0 >> 5);
  end
  always #5 clk = ~clk;
  initial begin #8; repeat (60) begin $display("%0d %h %h %h %h %h", cyc, {o0}, {o1}, {o2}, {o3}, {oh}); #5 $display("%0d %h %h %h %h %h", cyc, {o0}, {o1}, {o2}, {o3}, {oh}); #5; end $finish; end
  initial begin #7 rst_n = 0; #20 rst_n = 1; #200 rst_n = 0; #20 rst_n = 1; end
endmodule
