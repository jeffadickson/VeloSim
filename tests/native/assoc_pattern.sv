// VSIM-M10-QUAL-027. Test keys and values independently in both output paths.
module t;
  string names[int];
  string words[string];
  int codes[string];
  int numbers[int];
  string item;
  initial begin
    $display("%p", names);
    names[15]="hi"; names[2]="ok";
    words["two"]="beta"; words["one"]="alpha";
    codes["zero"]=0; codes["max"]=255;
    numbers[10]=31; numbers[0]=0;
    item=words["one"];
    $display("%p",names);
    $display("%p",words);
    $display("%p",codes);
    $display("%p",numbers);
    $display("%p|%s",item,item);
    $display("%s",$sformatf("%p",names));
    $display("%s",$sformatf("%p",words["one"]));
    $finish;
  end
endmodule
