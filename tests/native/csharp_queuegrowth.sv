// VSIM-M10-QUAL-227. Exercise the feasible pairs and both freeze directions.
class Packet;
  rand int q[$];
  rand int minimum;
  constraint bounds { minimum > 1; q.size() > minimum; q.size() < 6; }
endclass
class Entry;
  rand int data[$];
  rand int rows[$][$];
  int tag;
  constraint shape { data.size() == 4; rows.size() == 3; }
endclass
class Group;
  rand Entry entries[];
  constraint extent { entries.size == 5; }
endclass
module t;
  initial begin
    automatic Packet p=new;
    automatic Group g=new;
    automatic Entry e=new;
    automatic Entry other=new;
    int corner;
    int first;
    p.srandom(345001);
    repeat(6000) begin
      if (!p.randomize()) $stop;
      if (p.minimum<2 || p.q.size()<=p.minimum || p.q.size()>5) $stop;
      if (p.minimum==4) corner++;
      if (p.q.size()==3) first++;
    end
    // Each corner represents exactly one of six legal pairs.
    if (corner<800 || corner>1200 || first<800 || first>1200) $stop;
    p.minimum.rand_mode(0);
    p.minimum=4;
    if (!p.randomize() || p.q.size()!=5 || p.minimum!=4) $stop;
    p.q.rand_mode(0);
    p.minimum=5;
    if (p.randomize()) $stop;
    if (p.minimum!=5 || p.q.size()!=5) $stop;
    p.minimum.rand_mode(1);
    if (!p.randomize() || p.q.size()!=5 || p.minimum>=5) $stop;
    g.entries=new[3];
    g.entries[0]=e;
    g.entries[1]=e;
    g.entries[2]=other;
    e.tag=13;
    e.data.push_back(32);
    other.data.rand_mode(0);
    if (g.randomize()) $stop;
    if (g.entries.size()!=3 || e.data.size()!=1 || e.data[0]!=32) $stop;
    other.data.rand_mode(1);
    if (!g.randomize()) $stop;
    if (g.entries.size()!=5 || g.entries[3]!=null || g.entries[4]!=null) $stop;
    if (g.entries[0]!=e || g.entries[1]!=e || e.tag!=13) $stop;
    if (e.data.size()!=4 || e.rows.size()!=3 || other.data.size()!=4) $stop;
    if (!g.randomize() || g.entries[4]!=null) $stop;
    $display("QUEUE_OK");
    $finish;
  end
endmodule
