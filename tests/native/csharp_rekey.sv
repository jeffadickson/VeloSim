// In Verilator compatibility mode equal-width integral map indices
// are reinterpreted by bit pattern. Exercise both conversion directions.
module t;
  int signed_map[int];
  int unsigned_map[bit [31:0]];
  int roundtrip[bit [31:0]];
  initial begin
    signed_map[2]=8;
    unsigned_map='{32'hffffffff:71,32'h80000000:49,5:12,default:33};
    signed_map=unsigned_map;
    if (signed_map.size()!=3 || signed_map.exists(2)) $stop;
    if (signed_map[-1]!=71 || signed_map[32'sh80000000]!=49) $stop;
    if (signed_map[7]!=33 || signed_map[5]!=12) $stop;
    roundtrip=signed_map;
    signed_map[-1]=22;
    if (roundtrip[32'hffffffff]!=71 || unsigned_map[32'hffffffff]!=71) $stop;
    if (roundtrip[32'h80000000]!=49 || roundtrip[8]!=33) $stop;
    $display("INDEX_COPY_OK");
    $finish;
  end
endmodule
