// The same definition appears in two sibling instances. Upward
// references must find the current instance, while $root bypasses it.
module Tap(output wire [7:0] observed);
  wire [3:0] here=Bank.data;
  assign observed={here,$root.t.first.data};
endmodule
module Bank(input bit [3:0] data, output wire [7:0] observed);
  Tap child(observed);
endmodule
module t;
  bit [3:0] a,b;
  wire [7:0] p,q;
  Bank first(a,p);
  Bank second(b,q);
  initial begin
    a=2; b=9;
    #1;
    if (p!==8'h22 || q!==8'h92) $stop;
    $root.t.b=3;
    a=6;
    #1;
    if (p!==8'h66 || q!==8'h36) $stop;
    $display("ROOTSCOPE_OK");
    $finish;
  end
endmodule
