// A loop of combinational logic that is large enough to be divided into cells. It has three blocks, and needs a pass
// for each of 200 bits.
module t;
  logic clk = 0, in = 0;
  logic [199:0] first, middle, last;
  logic [7:0] key = 0;
  always_comb begin
    first = {last[198:0], in};
    first = first ^ ((200'(key[0]) << 0) ^ (200'(key[1]) << 3) ^ (200'(key[2]) << 6) ^ (200'(key[3]) << 9) ^ (200'(key[4]) << 12) ^ (200'(key[5]) << 15) ^ (200'(key[6]) << 18) ^ (200'(key[7]) << 21) ^ (200'(key[0]) << 24) ^ (200'(key[1]) << 27) ^ (200'(key[2]) << 30) ^ (200'(key[3]) << 33) ^ (200'(key[4]) << 36) ^ (200'(key[5]) << 39) ^ (200'(key[6]) << 42) ^ (200'(key[7]) << 45) ^ (200'(key[0]) << 48) ^ (200'(key[1]) << 51) ^ (200'(key[2]) << 54) ^ (200'(key[3]) << 57) ^ (200'(key[4]) << 60) ^ (200'(key[5]) << 63) ^ (200'(key[6]) << 66) ^ (200'(key[7]) << 69) ^ (200'(key[0]) << 72) ^ (200'(key[1]) << 75) ^ (200'(key[2]) << 78) ^ (200'(key[3]) << 81) ^ (200'(key[4]) << 84) ^ (200'(key[5]) << 87) ^ (200'(key[6]) << 90) ^ (200'(key[7]) << 93) ^ (200'(key[0]) << 96) ^ (200'(key[1]) << 99) ^ (200'(key[2]) << 102) ^ (200'(key[3]) << 105) ^ (200'(key[4]) << 108) ^ (200'(key[5]) << 111) ^ (200'(key[6]) << 114) ^ (200'(key[7]) << 117));
  end
  always_comb begin
    middle = first ^ ((200'(key[0]) << 0) ^ (200'(key[1]) << 3) ^ (200'(key[2]) << 6) ^ (200'(key[3]) << 9) ^ (200'(key[4]) << 12) ^ (200'(key[5]) << 15) ^ (200'(key[6]) << 18) ^ (200'(key[7]) << 21) ^ (200'(key[0]) << 24) ^ (200'(key[1]) << 27) ^ (200'(key[2]) << 30) ^ (200'(key[3]) << 33) ^ (200'(key[4]) << 36) ^ (200'(key[5]) << 39) ^ (200'(key[6]) << 42) ^ (200'(key[7]) << 45) ^ (200'(key[0]) << 48) ^ (200'(key[1]) << 51) ^ (200'(key[2]) << 54) ^ (200'(key[3]) << 57) ^ (200'(key[4]) << 60) ^ (200'(key[5]) << 63) ^ (200'(key[6]) << 66) ^ (200'(key[7]) << 69) ^ (200'(key[0]) << 72) ^ (200'(key[1]) << 75) ^ (200'(key[2]) << 78) ^ (200'(key[3]) << 81) ^ (200'(key[4]) << 84) ^ (200'(key[5]) << 87) ^ (200'(key[6]) << 90) ^ (200'(key[7]) << 93) ^ (200'(key[0]) << 96) ^ (200'(key[1]) << 99) ^ (200'(key[2]) << 102) ^ (200'(key[3]) << 105) ^ (200'(key[4]) << 108) ^ (200'(key[5]) << 111) ^ (200'(key[6]) << 114) ^ (200'(key[7]) << 117));
    middle = middle ^ (200'(key) << 3);
  end
  always_comb last = middle ^ (200'(key) << 3);
  always #5 clk = ~clk;
  always @(posedge clk) begin in <= ~in; key <= key + 8'h35; end
  initial begin
    #12;
    repeat (5) begin
      $display("%h %h %h", key, first, last);
      #10;
    end
    $finish;
  end
endmodule
