// Whole arrays, rows and slices in a four-state model: x and z survive copies, an unknown condition merges the
// elements (IEEE 1800-2023 11.4.11), and a row with an unknown index reads as x and stores nothing (7.4.5).
module fourarrays_pass(input logic [3:0] a [3], output logic [3:0] y [2:0]); assign y = a; endmodule
module fourarrays(input logic clk);
  logic [5:0] low = 4;
  localparam int lut[16] = '{default: 7};
  int bad = 0, cycle = 0;
  logic [3:0] up [3] = '{4'd1, 4'bx01z, 4'd3}, down [2:0], late [3], piped [2:0], chosen [3], table_ [2][3], copy [2][3], back [1:0][2:0];
  bit [3:0] known [3]; logic [69:0] wide [2], wide2 [2], cube [2][2:0][2], cube2 [2][2:0][2]; logic pick = 1'bx, start; int row = 1; logic [1:0] at;
  localparam int cells_lut[2][2] = '{'{1,2},'{3,4}};
  typedef struct packed { bit [3:0] hi; bit [3:0] lo; } response_t;
  localparam response_t responses[2] = '{'{1,2},'{3,4}};
  int startup = lut[row], cell_start = cells_lut[row][row];
  typedef struct packed {logic [3:0] a; logic [2:0] b;} pair_t; pair_t pairs [2], pairs2 [2];
  logic [3:0] left [3], right [3], one, zero_or [3];
  fourarrays_pass pass(.a(up), .y(piped));
  assign chosen = pick ? left : right;
  always_comb zero_or = start ? up : '{default: 4'bz};
  always_ff @(posedge clk) begin late <= up; if (cycle == 7) up <= '{late[2], one, 4'bzz11}; end
  task automatic want(input int what, input logic [47:0] got, input logic [47:0] expected);
    if (got !== expected) begin bad++; $display("%0d %b instead of %b", what, got, expected); end
  endtask
  `define ROW(r) {r[0], r[1], r[2]}
  always @(posedge clk) begin cycle <= cycle + 1; case (cycle)
  0: begin
    want(41, 48'(cell_start), 4);
    want(42, 48'(cells_lut[at][row]), 0);
    want(43, 48'(cells_lut[row][at]), 0);
    want(44, 48'(responses[at]), 0);
    want(45, 48'(responses[row]), 48'h34);
    want(37, 48'(startup), 7);
    want(38, 48'(known[at]), 0);
    want(39, 48'(lut[at]), 0);
    want(40, 48'(lut[row]), 7);
    want(1, 48'(`ROW(up)), 48'b00001x01z0011); want(2, 48'(`ROW(down)), 48'b0xxxxxxxxxxxx);
    down = up; want(3, 48'(`ROW(down)), 48'b00011x01z0001);
    known = up; want(4, 48'({known[0], known[1], known[2]}), 48'b0000100100011);
    table_ = '{'{1, 2, 3}, '{default: 4'b1x0z}}; want(5, 48'({`ROW(table_[0]), `ROW(table_[1])}), 48'b00001001000111x0z1x0z1x0z);
    copy = table_; back = table_; want(6, 48'({`ROW(copy[0]), `ROW(copy[1])}), 48'b00001001000111x0z1x0z1x0z);
    want(7, 48'({`ROW(back[0]), `ROW(back[1])}), 48'b01x0z1x0z1x0z001100100001);
    copy[row] = up; want(8, 48'({`ROW(copy[0]), `ROW(copy[1])}), 48'b00001001000110001x01z0011);
    copy[at] = '{default: 0}; want(9, 48'({`ROW(copy[0]), `ROW(copy[1])}), 48'b00001001000110001x01z0011);
    down = copy[at]; want(10, 48'(`ROW(down)), 48'b0xxxxxxxxxxxx); row = 2; down = copy[row]; want(11, 48'(`ROW(down)), 48'b0xxxxxxxxxxxx);
    copy = '{2{up}}; want(12, 48'({`ROW(copy[0]), `ROW(copy[1])}), 48'b00001x01z00110001x01z0011);
    copy = '{default: up[1]}; want(13, 48'({`ROW(copy[0]), `ROW(copy[1])}), 48'b0x01zx01zx01zx01zx01zx01z);
    one = 4'bz1x0; left = '{default: one + 0}; want(14, 48'(`ROW(left)), 48'b0xxxxxxxxxxxx); left = '{default: {one[1:0], one[3:2]}}; want(15, 48'(`ROW(left)), 48'b0x0z1x0z1x0z1);
    left = '{4'd5, 4'bx1x0, 4'd7}; right = '{4'd5, 4'bx1x0, 4'd6}; end
  1: begin want(16, 48'(`ROW(chosen)), 48'b00101x1x0xxxx); pick = 1; end
  2: begin want(17, 48'(`ROW(chosen)), 48'b00101x1x00111); pick = 1'bz; end
  3: begin want(18, 48'(`ROW(chosen)), 48'b00101x1x0xxxx); pick = 0; end
  4: begin want(19, 48'(`ROW(chosen)), 48'b00101x1x00110);
    left[0:1] = right[1:2]; want(20, 48'(`ROW(left)), 48'b0x1x001100111); left = {right[0:1], one}; want(21, 48'(`ROW(left)), 48'b00101x1x0z1x0);
    wide = '{70'h2x_zzzz_0000_1111_2222, 70'h3}; wide2 = wide; want(22, 48'(wide2[0] >> 48), 48'b010_xxxx_zzzz_zzzz_zzzz_zzzz); if (wide2[1] !== 70'h3) bad++;
    pairs = '{'{4'bx, 3'd1}, '{a: 4'd2, b: 3'bz}}; pairs2 = pairs; want(23, 48'({pairs2[0], pairs2[1]}), 48'b0xxxx0010010zzz); end
  5: begin want(24, 48'(`ROW(piped)), 48'b00011x01z0001); want(25, 48'(`ROW(zero_or)), 48'b0xxxxxxxxxxxx); start = 0; end
  6: begin want(26, 48'(`ROW(zero_or)), 48'b0zzzzzzzzzzzz); start = 1; end
  7: begin want(27, 48'(`ROW(zero_or)), 48'b00001x01z0011); want(28, 48'(`ROW(late)), 48'b00001x01z0011); end
  8: begin want(29, 48'({`ROW(up), `ROW(late)}), 48'b00011z1x0zz110001x01z0011); end
  9: begin want(30, 48'(`ROW(late)), 48'b00011z1x0zz11); want(31, 48'(`ROW(piped)), 48'b0zz11z1x00011);
    cube = '{'{'{1, 2}, '{3, 4}, '{5, 70'hx}}, '{default: 70'hz}}; cube2 = cube; row = 1; cube2[1][row] = '{8, 9}; cube2[0][0] = cube2[1][row]; cube2[1][2][1] = 7;
    want(32, 48'({cube2[0][2][0][3:0], cube2[0][2][1][3:0], cube2[0][0][0][3:0], cube2[0][0][1][3:0], cube2[1][2][0][3:0], cube2[1][2][1][3:0], cube2[1][1][0][3:0], cube2[1][1][1][3:0]}), 48'b00001001010001001zzzz011110001001);
    want(33, 48'({cube[0][0][1][3:0], cube[1][1][1][3:0], cube[0][1][1][3:0]}), 48'b0xxxxzzzz0100);
    // `low - 6` is unsigned because low is, and still counts as -2.
    want(34, 48'(wide2[0][low - 6 +: 4]), 48'b010xx); wide2[0][low - 6 +: 4] = 4'b0111; want(35, 48'(wide2[0][3:0]), 48'b00001);
    want(36, 48'(wide2[0][32'hffffffff -: 2]), 48'b0xx);
    if (bad == 0) $display("FOURARRAYS_OK");
    $finish;
  end
  endcase end
endmodule
