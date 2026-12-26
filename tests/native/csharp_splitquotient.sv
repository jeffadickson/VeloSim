// VSIM-M10-QUAL-207. The size follows from a numerator with separate values.
class C;
  rand int n;
  rand bit [63:0] words[];
  constraint size_rule {words.size()==n/3; n inside {5,10};}
endclass
module t;
  C c;
  int bad;
  bit [3:0] sizes;
  initial begin
    c=new;
    repeat (40) begin
      if (c.randomize() != 1) bad |= 1;
      if (c.n != 5 && c.n != 10) bad |= 2;
      if (c.words.size() != c.n / 3) bad |= 4; else sizes[c.words.size()] = 1;
    end
    if (sizes != 4'b1010) bad |= 8;
    $display("bad %0h", bad); $finish;
  end
endmodule
