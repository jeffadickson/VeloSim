// VSIM-M10-QUAL-207. A guarded element is vacuous for empty arrays.
// Vary the scalar across exact and partial quotient intervals.
class Base;
  rand logic [63:0] words[];
  rand int bytes_n;
  constraint dimensions {words.size()==bytes_n/8; bytes_n inside {[0:31]};}
endclass
class Packet extends Base;
  constraint reserved {foreach(words[i]) if(i==1) words[i]=='0;}
endclass
class Q;
  rand int q[$];
  constraint len {q.size()==5;}
  constraint by_index {foreach(q[j]) q[j]==j*17;}
endclass
module t;
  Packet p;
  Q q;
  int seen;
  bit high_seen;
  initial begin
    p=new;
    q=new;
    seen=0;
    high_seen=0;
    repeat(128) begin
      if(!p.randomize()) $stop;
      if(p.bytes_n<0 || p.bytes_n>31 || p.words.size()!=p.bytes_n/8) $stop;
      seen=seen | (1<<p.words.size());
      if(p.words.size()>1 && p.words[1]!=0) $stop;
      if(p.words.size()>0 && (p.words[0]>>32)!=0) high_seen=1;
    end
    if(seen!=15 || !high_seen) $stop;
    p.words=new[2];
    p.words[0]=55;
    p.words[1]=0;
    p.words.rand_mode(0);
    repeat(12) begin
      if(!p.randomize() || p.words[0]!=55 || p.bytes_n<16 || p.bytes_n>23) $stop;
    end
    p.words[1]=7;
    if(p.randomize() || p.words[1]!=7) $stop;
    if(!q.randomize() || q.q.size()!=5) $stop;
    foreach(q.q[j]) if(q.q[j]!=j*17) $stop;
    $display("INHERITED_SIZE_OK");
    $finish;
  end
endmodule
