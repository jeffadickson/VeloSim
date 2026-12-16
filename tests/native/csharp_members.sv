// VSIM-M10-QUAL-216. Non-rand state is an input to the joint draw.
typedef struct {
  rand bit [7:0] key;
  rand int value;
  int keep;
} row_t;
typedef union packed {
  bit [15:0] raw;
  bit [15:0] alias_bits;
} word_t;
class Row;
  rand row_t row;
  constraint validate {
    row.key inside {8'h12,8'h81,8'h12};
    row.value inside {[1:7]};
    row.keep==42;
  }
endclass
class Word;
  rand word_t word;
  constraint nibble { word.raw[7:4] inside {[3:5]}; }
endclass
module t;
  Row r;
  Word w;
  int hits;
  int above;
  int below;
  initial begin
    r=new;
    w=new;
    r.srandom(317001);
    w.srandom(317002);
    r.row.keep=42;
    repeat (4096) begin
      if (!r.randomize()) $stop;
      if (r.row.keep!=42 || r.row.value<1 || r.row.value>7) $stop;
      if (r.row.key==8'h12) hits++;
      else if (r.row.key!=8'h81) $stop;
      if (!w.randomize()) $stop;
      if (w.word.raw!=w.word.alias_bits) $stop;
      if (((w.word.raw>>4)&15)<3 || ((w.word.raw>>4)&15)>5) $stop;
      if ((w.word.raw & 16'h8000)!=0) above++;
      if ((w.word.raw & 16'h0001)!=0) below++;
    end
    if (hits<1750 || hits>2350 || above<1750 || above>2350 || below<1750 || below>2350) $stop;
    r.row.key=9;
    r.row.value=13;
    r.row.keep=43;
    if (r.randomize()) $stop;
    if (r.row.key!=9 || r.row.value!=13 || r.row.keep!=43) $stop;
    w.word.raw=0;
    w.word.rand_mode(0);
    if (w.randomize() || w.word.alias_bits!=0) $stop;
    w.word.raw=16'h1234;
    if (!w.randomize() || w.word.alias_bits!=16'h1234) $stop;
    $display("MEMBER_OK");
    $finish;
  end
endmodule
