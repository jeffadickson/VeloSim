// VSIM-M10-QUAL-030. Leading zero limbs do not change a wildcard key.
module t;
  string words[*];
  initial begin
    words[79'h4141]="first";
    words[100'h123456789abcdef]="second";
    $display("%s %s %0d",words["AA"],words[64'h123456789abcdef],words.num());
    words.delete(90'h4141);
    $display("%0d %0d",words.exists("AA"),words.size());
    $finish;
  end
endmodule
