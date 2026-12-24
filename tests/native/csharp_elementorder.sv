// A mode-first draw must not weight modes by the number of legal arrays.
typedef struct { rand bit l; rand bit r; } Plain;
typedef struct packed { bit l; bit r; } Packed;
class Frame;
  rand bit [1:0] mode;
  rand bit [7:0] data[4];
  rand Plain unpacked_words[3];
  rand Packed packed_words[3];
  rand int x[3];
  rand int y;
  constraint choice {
    foreach (data[i]) {
      solve mode before data[i];
      if (mode==0) data[i]==8'd0;
      else data[i] inside {[8'd1:8'd255]};
    }
  }
  constraint before_y { solve x[0] before y; }
  constraint left {
    foreach (unpacked_words[i]) {
      solve mode before unpacked_words[i].r;
      solve unpacked_words[i].l before unpacked_words[i].r;
    }
  }
  constraint right {
    foreach (packed_words[i]) {
      solve mode before packed_words[i].l;
      solve packed_words[i].r before packed_words[i].l;
    }
  }
endclass
module t;
  Frame f;
  int tally[4];
  int visited;
  int frozen;
  int lhs;
  int rhs;
  initial begin
    f=new();
    f.srandom(368001);
    repeat(4096) begin
      if (!f.randomize()) $stop;
      tally[f.mode]++;
      foreach(f.data[i]) begin
        if ((f.data[i]==0)!=(f.mode==0)) $stop;
        visited++;
      end
      lhs |= 1 << {f.unpacked_words[1].l,f.unpacked_words[1].r};
      rhs |= 1 << {f.packed_words[2].l,f.packed_words[2].r};
    end
    if (visited!=16384 || lhs!=15 || rhs!=15) $stop;
    foreach(tally[i]) begin
      if (tally[i]<850 || tally[i]>1200) $stop;
    end
    frozen=f.data[2];
    f.data.rand_mode(0);
    repeat (32) begin
      if (!f.randomize()) $stop;
      if (f.data[2]!=frozen) $stop;
      foreach(f.data[i]) if ((f.data[i]==0)!=(f.mode==0)) $stop;
    end
    $display("ORDER_OK");
    $finish;
  end
endmodule
