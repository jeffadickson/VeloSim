// Dynamic arrays and queues inside arrays that are structure members, and their elements as output arguments.
module t;
  class I; int x; function new(int a); x=a; endfunction endclass
  typedef struct { I arr[2][][$]; int d[][]; string q[$][$]; string s[2][$]; int f[]; } r_t; r_t r, w; int k, a[1:0], z[$];
  function int bump(ref int x); x++; return x; endfunction
  int m[][], b;
  function int take(ref int x); take = x; x = 5; endfunction
  function automatic int give(output int x); x = 9; return 1; endfunction
  class C; int m[][]; function int take(ref int x); take = x; x = 2; endfunction endclass
  C c;
  int dyn[], fifo[$], pos, seen;
  typedef logic [95:0] word_t;
  word_t words[], word_queue[$], captured;
  int source[$];
  task automatic replace_all(ref int old_item, ref int q[$], input int incoming[$]);
    q = incoming;
    // A stale write must never reach a new element in reused storage.
    old_item = 99;
  endtask
  task automatic replace_self(ref int old_item, ref int q[$]);
    q = {old_item, q[0]};
    old_item = 77;
  endtask
  task automatic change_word(ref word_t a, ref word_t b, output word_t observed);
    a[95:16] = 80'h8765_4321_0011_2233_4455;
    observed = b;
    b[15:0] = 16'hbeef;
  endtask
  task automatic relay_word(ref word_t a, ref word_t q[$]);
    q.push_front(96'h55);
    change_word(a, q[1], captured);
    a = captured;
  endtask
  task automatic alter(ref int a, ref int b, output int observed);
    a += 2; observed = b; b += 3;
  endtask
  task automatic change(ref int a, ref int live[], input int snapshot[], output int observed);
    a += 4; observed = live[0] + snapshot[0]; live[0] += 1;
  endtask
  task automatic shift(ref int a, ref int q[$]);
    q.push_front(10); a += 3;
    void'(q.pop_front()); a += 2;
  endtask
  task automatic remove_one(ref int q[$]);
    q.delete(2);
  endtask
  task automatic edit_middle(ref int left, ref int right, ref int same, ref int q[$]);
    q.insert(3, 99);
    left += 10; right += 20;
    if (same != 24 || q[1] != 12 || q[3] != 99 || q[4] != 24) $stop;
    remove_one(q);
    left += 10; same += 20;
    if (right != 44 || q[0] != 1 || q[1] != 22 || q[2] != 99 || q[3] != 44) $stop;
  endtask
  task automatic snapshot_only(ref int a, inout int saved[], output int observed);
    a += 1; observed = saved[0]; saved[0] += 2;
  endtask
  int numbered[int], incoming_keys[int], named[string];
  word_t indexed_words[int];
  typedef struct packed {byte guard; word_t value; byte tail;} packet_t;
  packet_t packet, packets[3], moved[$];
  task automatic move_packet(ref word_t item, ref packet_t q[$]);
    q.push_front('0);
    change_word(item, q[1].value, captured);
  endtask
  typedef struct packed {byte guard; int value; bit [47:0] tail;} guarded_t;
  guarded_t packed_item;
  task automatic reset_keys(ref int item, ref int live[int], input bit clear_first);
    if (clear_first) live.delete();
    live = incoming_keys;
    item = 99;
  endtask
  task automatic replace_key(ref int item, ref int live[int]);
    item += 1;
    if (live[5] != 16) $stop;
    live.delete(5);
    live[5] = 37;
    item = 99;
  endtask
  initial begin
    numbered[5] = 10; numbered[6] = 11; pos = 5;
    alter(numbered[pos++], numbered[5], seen);
    if (pos != 6 || seen != 12 || numbered[5] != 15 || numbered[6] != 11) $stop;
    replace_key(numbered[5], numbered);
    if (numbered[5] != 37) $stop;
    incoming_keys[5] = 18;
    reset_keys(numbered[5], numbered, 0);
    if (numbered[5] != 18) $stop;
    reset_keys(numbered[5], numbered, 1);
    if (numbered[5] != 18) $stop;
    alter(named["key"], named["key"], seen);
    if (seen != 2 || named["key"] != 5) $stop;
    indexed_words[4] = 96'h2345;
    change_word(indexed_words[4], indexed_words[4], captured);
    if (captured !== 96'h8765_4321_0011_2233_4455_2345 ||
        indexed_words[4] !== 96'h8765_4321_0011_2233_4455_beef) $stop;
    packet = {8'haa, 96'h1234, 8'hbb};
    change_word(packet.value, packet.value, captured);
    if (captured !== 96'h8765_4321_0011_2233_4455_1234 ||
        packet !== 112'haa87_6543_2100_1122_3344_55be_efbb) $stop;
    packets[1] = {8'haa, 96'h6789, 8'hbb}; packets[2] = '1; pos = 1;
    change_word(packets[pos++].value, packets[1].value, captured);
    if (pos != 2 || captured !== 96'h8765_4321_0011_2233_4455_6789 ||
        packets[1] !== packet || packets[2] !== '1) $stop;
    moved.push_back({8'haa, 96'h4321, 8'hbb});
    move_packet(moved[0].value, moved);
    if (moved[0] !== '0 || moved[1] !== packet || captured !== 96'h8765_4321_0011_2233_4455_4321) $stop;
    packed_item = {8'haa, 32'd30, 48'hbb};
    alter(packed_item.value, packed_item.value, seen);
    if (seen != 32 || packed_item !== {8'haa, 32'd35, 48'hbb}) $stop;
    r.arr[1] = new[3]; r.arr[1][2][0]=new(10); $display("%0d %0d", r.arr[1].size(), r.arr[1][2].size()); r.arr[1][2].push_back(new(4)); $display("%0d %0d", r.arr[1][2][0].x, r.arr[1][2][1].x);
    k=2; r.arr[1][k][0].x=7; $display("%0d %b", r.arr[1][2][0].x, r.arr[0].size()==0); $display("%0d", bump(r.arr[1][2][0].x)); $display("%0d",r.arr[1][2][0].x);
    r.d=new[2]; r.d[1]=new[3]; r.d[1][2]=5; r.d[1][7]=1; $display("%0d %0d", r.d[1][2], r.d[9][9]); r.s[1].push_back("a"); r.s[1]={r.s[1],"b"}; $display("%p", r.s[1]);
    a[1]=1; a[0]=2; r.f=a; r.f=new[3](r.f); $display("%p", r.f); r.f='{r.f[1], r.f[0]}; z=r.f; $display("%p %p", r.f, z); r.d='{'{1,2},'{3}}; $display("%p", r); w=r; w.d[0][0]=9; $display("%0d %0d", r.d[0][0], w.d[0][0]); 
    m = new[2]; m[0] = new[4]; m[0][1] = 10; b = take(m[0][1]); $display("%0d %0d", b, m[0][1]); void'(give(m[0][2])); $display("%0d", m[0][2]);
    c = new; b = c.take(m[0][1]); $display("%0d %0d", b, m[0][1]);
    c.m = new[2]; c.m[1] = new[2]; c.m[1][1] = 3; b = take(c.m[1][1]); $display("%0d %0d", b, c.m[1][1]); void'(give(c.m[1][0])); $display("%0d", c.m[1][0]);
    void'(give(m[0][9]));
    dyn = new[2]; dyn[0] = 5; dyn[1] = 9; pos = 0;
    alter(dyn[pos++], dyn[0], seen);
    if (seen != 7 || dyn[0] != 10 || dyn[1] != 9 || pos != 1) $stop;
    change(dyn[0], dyn, dyn, seen);
    if (seen != 24 || dyn[0] != 15) $stop;
    snapshot_only(dyn[0], dyn, seen);
    if (seen != 15 || dyn[0] != 17) $stop;
    fifo.push_back(4); fifo.push_back(11);
    shift(fifo[0], fifo);
    if (fifo[0] != 9 || fifo[1] != 11) $stop;
    fifo = '{1, 2, 3, 4, 5, 6};
    pos = 3;
    edit_middle(fifo[1], fifo[pos++], fifo[3], fifo);
    if (pos != 4 || fifo.size() != 6 || fifo[1] != 22 || fifo[3] != 44 || fifo[5] != 6) $stop;
    fifo = '{1,2,3}; source = '{4,5,6};
    replace_all(fifo[1], fifo, source);
    if (fifo[0] != 4 || fifo[1] != 5 || fifo[2] != 6) $stop;
    replace_self(fifo[1], fifo);
    if (fifo.size() != 2 || fifo[0] != 5 || fifo[1] != 4) $stop;
    words = new[2]; words[0] = 96'h1234; words[1] = 96'h4321; pos = 0;
    change_word(words[pos++], words[0], captured);
    if (captured !== 96'h8765_4321_0011_2233_4455_1234 || pos != 1 ||
        words[0] !== 96'h8765_4321_0011_2233_4455_beef || words[1] !== 96'h4321) $stop;
    word_queue.push_back(96'h6789);
    relay_word(word_queue[0], word_queue);
    if (word_queue[0] !== 96'h55 || word_queue[1] !== 96'h8765_4321_0011_2233_4455_6789) $stop;
    pos = 0; m[0][0] = 8;
    alter(m[pos++][0], m[0][0], seen);
    if (seen != 10 || m[0][0] != 13 || pos != 1) $stop;
    $display("RECORDROWS_OK"); $finish; end
endmodule
