// Packed dimensions after the enum apply to whole elements.
module t;
  enum logic [7:0] {First=8'h96, Second=8'h31} [3:2] codes;
  enum logic [3:0] {Upper=4'hc, Lower=4'h7} [2:3] nibbles;
  initial begin
    codes[2]=First;
    codes[3]=Second;
    if ($bits(codes)!=16 || codes!=16'h3196) $stop;
    if (codes[2]!=First || codes[3]!=Second) $stop;
    nibbles[2]=Upper;
    nibbles[3]=Lower;
    if ($bits(nibbles)!=8 || nibbles!=8'hc7) $stop;
    if (nibbles[2]!=Upper || nibbles[3]!=Lower) $stop;
    $display("PACKED_ENUM_OK");
    $finish;
  end
endmodule
