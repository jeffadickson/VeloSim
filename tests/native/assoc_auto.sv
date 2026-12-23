// VSIM-M10-QUAL-033. Static storage survives reentry, automatic maps do not.
module t;
  int i;
  initial begin
    for(i=0; i<4; i++) begin
      automatic int empty_map[int];
      automatic int seeded[int] = '{1:i, default:17};
      static int kept[int] = '{default:0};
      $display("%0d %0d %0d %0d",empty_map.size(),seeded[1],seeded[9],kept.size());
      empty_map[i]=9;
      kept[i]=i;
      seeded[1]=99;
      if(i==0) continue;
      if(i==2) break;
    end
    $finish;
  end
endmodule
