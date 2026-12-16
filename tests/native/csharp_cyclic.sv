// VSIM-M10-QUAL-191. Check every cycle, not just marginal frequencies.
typedef enum logic [59:0] {
  SMALL=60'h2, MID=60'h1000_0000_0002, LARGE=60'h1345_0000_0002
} Code;
class Draw;
  randc bit [7:0] slot;
  randc Code code;
  rand bit [7:0] gate;
  constraint keep { slot inside {[2:4], [9:11]}; }
  constraint valid { gate==7; }
endclass
class Shade;
  typedef enum bit [3:0] { A=1, B=3, C=7, D=15 } Tone;
  randc Tone color;
  constraint allowed { color>A; color<=C; }
endclass
module t;
  initial begin
    automatic Draw d=new;
    automatic Shade s=new;
    automatic int used;
    automatic int labels;
    automatic int prior;
    repeat (32) begin
      used=0;
      repeat (2) begin
        labels=0;
        repeat (3) begin
          if (!d.randomize() || d.gate!=7) $stop;
          if ((used & (1 << d.slot))!=0) $stop;
          used=used | (1 << d.slot);
          if (d.code==SMALL) labels=labels | 1;
          else if (d.code==MID) labels=labels | 2;
          else if (d.code==LARGE) labels=labels | 4;
          else $stop;
          prior=d.slot;
          d.gate=8;
          d.gate.rand_mode(0);
          if (d.randomize() || d.slot!=prior || d.gate!=8) $stop;
          d.gate.rand_mode(1);
        end
        if (labels!=7) $stop;
      end
      if (used!=3612) $stop;
      if (!s.randomize()) $stop;
      prior=s.color;
      if (!s.randomize()) $stop;
      if (!((prior==3 && s.color==7) || (prior==7 && s.color==3))) $stop;
    end
    $display("CYCLIC_OK");
    $finish;
  end
endmodule
