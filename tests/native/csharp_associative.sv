// VSIM-M10-QUAL-179. Detect singleton storage, vacuous foreach, wrong
// signed ordering, insertion on reads and randomization of absent keys.
typedef enum int { BELOW=-3, ABOVE=12 } level_t;
class MapBatch;
  rand bit [4:0] data[int];
  constraint contents { foreach(data[i]) data[i]==4; }
  constraint count_c { data.size()==2; }
endclass
module t;
  bit [6:0] words[string];
  int levels[level_t];
  initial begin
    automatic MapBatch b=new;
    automatic int visits=0;
    automatic int ok;
    automatic int changes=0;
    if (!std::randomize(words) || words.size()!=0) $stop;
    words["z"]=0;
    words["a"]=0;
    repeat (16) begin
      if (!std::randomize(words)) $stop;
      if (words.size()!=2 || !words.exists("a") || !words.exists("z")) $stop;
      if (words["a"]!=words["z"]) changes++;
    end
    if (!changes) $stop;
    foreach (words[k]) begin
      visits++;
      if (visits==1 && k!="a") $stop;
      if (visits==2 && k!="z") $stop;
    end
    if (visits!=2) $stop;
    levels[ABOVE]=9;
    levels[BELOW]=5;
    visits=0;
    foreach (levels[l]) begin
      visits++;
      if (visits==1 && levels[l]!=5) $stop;
      if (visits==2 && levels[l]!=9) $stop;
    end
    if (visits!=2) $stop;
    b.data[87]=2;
    if (b.data[-5]!=0 || b.data.size()!=1) $stop;
    ok=b.randomize();
    if (ok || b.data.size()!=1 || b.data[87]!=2) $stop;
    b.data[-5]=9;
    ok=b.randomize();
    if (!ok || b.data.size()!=2) $stop;
    visits=0;
    foreach (b.data[i]) begin
      visits++;
      if (b.data[i]!=4) $stop;
      if (i==-5 && visits==1) continue;
      if (i!=87 || visits!=2) $stop;
    end
    if (visits!=2) $stop;
    $display("MAP_OK");
    $finish;
  end
endmodule
