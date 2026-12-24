// Indexed members of structures that hold strings, handles or queues. An invalid index reads
// the default value and drops the write.
module t;
  class Item;
    int count;
    function new(int n); count = n; endfunction
    function int twice(); return count * 2; endfunction
  endclass
  typedef struct { string name; int value; } entry_t;
  typedef struct { string s[2]; int q[$]; int d[]; Item one; Item pair[2]; Item list[$]; entry_t e[2]; } record_t;
  typedef struct { real level; int q[$]; int count; } sample_t;
  record_t r;
  sample_t samples[2]; // No strings: elements are still reached by member.
  entry_t map[string], queue[$];
  int i;
  initial begin
    i = 5;
    if (r.q[i] != 0 || r.s[i] != "" || r.d[i] != 0 || r.s[-1] != "") $stop;
    r.q[7] = 1; r.d[3] = 4; i = 100000000; r.s[i] = "x"; r.d[i] = 1;
    if (r.q.size() != 0 || r.d.size() != 0 || r.s[0] != "" || r.s[1] != "") $stop;
    r.q[0] = 9; // One past the end appends.
    if (r.q.size() != 1 || r.q[0] != 9) $stop;
    r.one = new(3); r.pair[1] = new(4); r.list.push_back(new(5));
    if (r.one.count != 3 || r.pair[1].count != 4 || r.list[0].count != 5) $stop;
    i = 0; r.list[i].count += 2;
    if (r.list[0].twice() != 14 || r.one.twice() != 6) $stop;
    r.e[1].value = 8; r.e[1].name = "k"; r.e[i].value = 7;
    if (r.e[1].value != 8 || r.e[1].name != "k" || r.e[0].value != 7) $stop;
    if (map["a"].value != 0 || map.size() != 0) $stop; // Reading adds no key.
    map["a"].value = 3;
    if (map["a"].value != 3 || map.size() != 1) $stop;
    queue[0].value = 5; queue[3].value = 1;
    if (queue.size() != 1 || queue[0].value != 5 || queue[9].value != 0) $stop;
    i = 1; samples[1].level = 2.5; samples[i].count = 7; samples[1].q.push_back(4);
    if (samples[1].level != 2.5 || samples[1].count != 7 || samples[1].q[0] != 4) $stop;
    if (samples[0].count != 0 || samples[0].q.size() != 0) $stop;
    $display("RECORDINDEX_OK");
    $finish;
  end
endmodule
