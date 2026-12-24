// VSIM-M10-QUAL-178. Verify result projections independently of array
// methods and make a contradictory inline size fail without replacing data.
module t;
  class Batch;
    rand bit [7:0] data[];
    rand bit [7:0] checksum;
    constraint length { data.size() == 4; }
    constraint parity { checksum == data.xor(); }
  endclass
  class Pick;
    rand bit [1:0] idx;
    rand bit [7:0] words[4];
    rand bit [7:0] selected;
    constraint order_c { solve idx before selected; }
    constraint pick { selected == words[idx]; }
    constraint limits { foreach(words[j]) words[j] inside {[8'd10:8'd50]}; }
  endclass
  class History;
    rand int q[$];
    function new(); q = '{3{5}}; endfunction
    constraint values { q[0] == 9; q[1] == 7; q[2] == 11; }
  endclass
  initial begin
    automatic Batch b=new;
    automatic Pick p=new;
    automatic History h=new;
    automatic int ok;
    automatic bit [7:0] old;
    automatic bit [7:0] first;
    automatic bit [7:0] expected;
    if (h.q.size()!=3 || h.q[0]!=5 || h.q[1]!=5 || h.q[2]!=5) $stop;
    ok=h.randomize();
    if (!ok || h.q.size()!=3 || h.q[0]!=9 || h.q[1]!=7 || h.q[2]!=11) $stop;
    repeat (128) begin
      ok=b.randomize();
      if (!ok || b.data.size()!=4) $stop;
      expected = b.data[0] ^ b.data[1] ^ b.data[2] ^ b.data[3];
      if (b.checksum!=expected) $stop;
      old=b.checksum;
      first=b.data[0];
      ok=b.randomize() with { data.size()==5; };
      if (ok || b.data.size()!=4 || b.checksum!=old || b.data[0]!=first) $stop;
      ok=p.randomize();
      if (!ok || p.words[p.idx]!=p.selected || p.selected<10 || p.selected>50) $stop;
    end
    $display("SEQUENCE_OK");
    $finish;
  end
endmodule
