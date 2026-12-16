// VSIM-M10-QUAL-222. Exercise all three outputs and reverse
// constraints on a shared word. The high bit crosses a limb boundary.
class Fold #(N=65);
  rand bit [N-1:0] word;
  rand bit all_set;
  rand bit odd;
  rand bit any_set;
  constraint a { all_set==&word; }
  constraint b { odd==^word; }
  constraint c { any_set==|word; }
  function void check();
    int count;
    int visits;
    foreach(word[i]) begin
      if (i!=N-1-visits) $stop;
      count+=word[i];
      visits++;
    end
    if (visits!=N || all_set!=(count==N) || any_set!=(count!=0) || odd!=(count&1)) $stop;
  endfunction
endclass
module t;
  Fold f;
  Fold #(2) pair;
  int visits;
  bit [-3:2] ascending;
  initial begin
    foreach(ascending[idx]) begin
      if (idx!=visits-3) $stop;
      visits++;
    end
    if (visits!=6) $stop;
    f=new;
    repeat (100) begin
      if (!f.randomize()) $stop;
      f.check();
    end
    f.word.rand_mode(0);
    f.word=65'h10000000000000000;
    if (!f.randomize() || !f.odd || f.all_set || !f.any_set) $stop;
    f.word.rand_mode(1);
    f.all_set=1;
    f.all_set.rand_mode(0);
    if (!f.randomize()) $stop;
    f.check();
    f.any_set=0;
    f.any_set.rand_mode(0);
    if (f.randomize() || f.word!=65'h1ffffffffffffffff) $stop;
    pair=new;
    pair.all_set=0;
    pair.odd=0;
    pair.any_set=1;
    pair.all_set.rand_mode(0);
    pair.any_set.rand_mode(0);
    pair.odd.rand_mode(0);
    if (pair.randomize()) $stop;
    pair.odd=1;
    repeat (64) begin
      if (!pair.randomize()) $stop;
      pair.check();
    end
    $display("FOLD_OK");
    $finish;
  end
endmodule
