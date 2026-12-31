// X reaches run-time code through nets, calls and real comparisons in four-state mode.
module t;
  typedef enum logic [1:0] {ZERO, ONE, TWO, THREE, XXX = 2'bxx} num_t;
  logic signed [3:0] value = -4'sd3;
  wire signed [3:0] net = value;
  wire [3:0] quotient = 4'd1 / 4'd0;
  logic [3:0] early = 0;

  // Constant arguments must not turn X into 0.
  function automatic logic member(input num_t n);
    return n inside {ONE, THREE};
  endfunction
  function automatic logic same(input num_t n = XXX);
    return n == ONE;
  endfunction

  // The size comes from the type, although the call itself can't be folded.
  function logic [6:0] kept;
    logic [6:0] last;
    kept = last;
  endfunction

  // Nets have their drivers' values when the first initial block runs.
  initial early = net;

  typedef struct { logic [7:0] hi; logic [3:0] lo; } item_t;
  typedef struct { logic [67:0] data; logic [2:0] mark; } wide_t;
  wide_t wide_item;
  item_t item;
  localparam item_t pairs[2] = '{'{1, 2}, '{3, 4}};
  int index = 0;
  typedef struct { string name; real weight; logic [7:0] data; } entry_t;
  typedef struct { int id; entry_t entry; bit flag; } box_t;
  box_t box, copied;
  entry_t rows[1:0][-1:0];
  int row = 1, col = -1;
  logic [1:0] unknown_row;
  class Leaf; logic [7:0] bits; endclass
  typedef struct { string label_text; logic [3:0] value; Leaf child; } link_t;
  class Holder; link_t link; endclass
  Holder h;
  Leaf leaf;
  class BaseItem;
    int id = 9;
    logic [7:0] data;
    function new(logic [7:0] bits = 8'h3x); data = bits; endfunction
  endclass
  class DerivedItem extends BaseItem;
    string name = "ok";
    int value;
    function new(int value, logic [7:0] bits);
      super.new(bits);
      this.value = value + id;
    endfunction
  endclass
  class DefaultItem extends BaseItem; endclass
  typedef struct { string descr; BaseItem child; } item_link_t;
  item_link_t item_link;
  DerivedItem derived;
  DefaultItem defaults;
  class FixedItem extends BaseItem(8'hzf);
    logic [7:0] copied = data;
  endclass
  class ChangedItem extends FixedItem;
    int total;
    function new(int n);
      int k = n + 2;
      total = k;
      super.data = 8'h5x;
    endfunction
  endclass
  ChangedItem changed;
  class DefaultChain;
    logic [7:0] bits;
    int result;
    function new(logic [7:0] src = 8'h3x, logic [7:0] copy_bits = src,
                 int lo = copy_bits[7:4], int combined = lo + src[7:4]);
      bits = copy_bits;
      result = combined;
    endfunction
  endclass
  class ImplicitChain extends DefaultChain; endclass
  class ExplicitChain extends DefaultChain;
    function new(int other, logic [7:0] arg);
      super.new(arg);
      result = result + other;
    endfunction
  endclass
  class FixedChain extends DefaultChain(8'h6z); endclass
  int task_dest, task_acc, task_explicit, task_other;
  task automatic update(input int x, output int y = task_dest, inout int z = task_acc,
                        input int step = x + z, input int amount = step + x);
    y = amount;
    z += step;
  endtask
  logic [7:0] task_bits, task_saved;
  task automatic exchange_bits(output logic [7:0] dst = task_saved,
                               inout logic [7:0] src = task_bits,
                               input logic [7:0] snapshot = src);
    src = 8'hz5;
    dst = snapshot;
  endtask
  class TaskOwner;
    int dest, acc = 10, bias = 5;
    task adjust(input int x, output int y = dest, inout int z = acc,
                input int step = x + z + bias, input int amount = step + x);
      y = amount;
      z += step;
    endtask
  endclass
  TaskOwner task_owner;
  int task_i, task_j, task_src[3], task_dst[3];
  task automatic update_slot(input int slot, output int result = task_dst[slot],
                             inout int state = task_src[slot], input int delta = slot + state);
    result = delta;
    state += 1;
  endtask
  task automatic task_toggle(inout logic b, input logic mask = 1);
    b ^= mask;
  endtask
  class TaskBase;
    int member_value;
    virtual task write_pair(ref int a, ref int b, inout int c);
      a += 1; c += b;
    endtask
    virtual task bump(input int x, output int y, inout int z, input int delta = x + z);
      y = delta; z += 1;
    endtask
  endclass
  class TaskDerived extends TaskBase;
    task write_pair(ref int a, ref int b, inout int c);
      a += 2; c += b;
    endtask
    task bump(input int x, output int y, inout int z, input int delta = x + z + 5);
      y = delta + 10; z += 2;
    endtask
  endclass
  TaskBase task_base;
  TaskDerived task_child;
  logic [7:0] ref_bits, ref_seen;
  task automatic alter(ref logic [7:0] a, ref logic [7:0] b, output logic [7:0] seen);
    a[7:4] = 4'b1xz0;
    seen = b;
    b[3:0] = 4'bz11x;
  endtask
  function automatic int combine_refs(ref int a, ref int b, input int snapshot = a);
    a += 2;
    b += 1;
    return a + snapshot;
  endfunction
  task automatic fixed_alias(ref int a, ref int live[3], input int snapshot[3], output int seen);
    a += 4;
    seen = live[1] + snapshot[1];
    live[1] += 2;
  endtask
  task automatic ref_defaults(ref int a = task_other, ref int b = task_other);
    a += 2;
    b += 3;
  endtask
  task automatic relay(ref int a, ref int b, output int seen);
    seen = combine_refs(a, b);
  endtask
  int takes;
  function automatic int take();
    takes = takes + 1;
    return takes;
  endfunction
  function automatic int calculate(int a, int b = a + 3, int c = a + b);
    return c;
  endfunction
  class Scale;
    int bias;
    function int adjust(int a, int b = a + bias, int c = a + b);
      return c + bias;
    endfunction
    function logic [7:0] keep(logic [7:0] a, logic [7:0] b = a);
      return b;
    endfunction
  endclass
  virtual class ScoreContract;
    pure virtual function int score(int x, int y = x + 5, int z = x + y);
  endclass
  class ScoreBase extends ScoreContract;
    int bias = 3;
    virtual function int score(int x, int y = x + bias, int z = x + y);
      return z + 1;
    endfunction
    function int indirect(int n); return score(n); endfunction
    virtual function logic [7:0] echo_bits(logic [7:0] x, logic [7:0] y = x);
      return 0;
    endfunction
  endclass
  class ScoreMid extends ScoreBase;
    function int score(int x, int y = x + bias + 10, int z = x + y);
      return super.score(x, y, z) + 20;
    endfunction
    function logic [7:0] echo_bits(logic [7:0] x, logic [7:0] y = x);
      return y;
    endfunction
  endclass
  class ScoreLast extends ScoreMid;
    function int score(int x, int y = x + bias + 30, int z = x + y);
      return super.score(x, y, z) + 40;
    endfunction
  endclass
  ScoreContract contract;
  ScoreBase score_base;
  ScoreMid score_mid;
  ScoreLast score_last;
  Scale scale;
  int answer;
  class CountedChain extends DefaultChain;
    function new(int input_value);
      super.new(input_value++);
      result = result + input_value;
    endfunction
  endclass
  CountedChain counted;
  DefaultChain chain;
  ImplicitChain implicit_chain;
  ExplicitChain explicit_chain;
  FixedChain fixed_chain;
  BaseItem base_item;
  link_t link;

  typedef struct packed {logic [7:0] guard; int value; logic [47:0] tail;} guarded_t;
  guarded_t packed_item, guarded_rows[3];
  int guard_index;
  initial begin
    // Mixed records keep native string and real values alongside logic planes.
    if ($sformatf("%p", box) != "'{id:'h0, entry:'{name:\"\", weight:0, data:'hxx}, flag:'h0}") $stop;
    box = '{17, '{"green", 2.5, 8'h3x}, 1'bx};
    copied = box;
    box.entry.name = "blue";
    if ($sformatf("%p", box) != "'{id:'h11, entry:'{name:\"blue\", weight:2.5, data:'h3x}, flag:'h0}") $stop;
    if ($sformatf("%0p", copied.entry) != "'{name:\"green\", weight:2.5, data:'h3x}") $stop;
    if (copied.entry.data !== 8'h3x || copied.entry.weight != 2.5 || copied.entry.name != "green") $stop;
    rows[row][col] = copied.entry;
    if ($sformatf("%p", rows[row][col++]) != "'{name:\"green\", weight:2.5, data:'h3x}") $stop;
    if (col != 0) $stop;
    rows[row][col].name = "z";
    rows[row][col].data = 8'hz3;
    if ($sformatf("%p", rows[row][col]) != "'{name:\"z\", weight:0, data:'hz3}") $stop;
    if ($sformatf("%p", rows[unknown_row][col]) != "'{name:\"\", weight:0, data:'hxx}") $stop;
    if ($sformatf("%p", rows[0][col+1]) != "'{name:\"\", weight:0, data:'hxx}") $stop;
    // A nested handle prints its type. A direct handle prints its contents.
    link.label_text = "active";
    link.value = 4'b11zz;
    if ($sformatf("%p", link) != "'{label_text:\"active\", value:'hZ, child:null}") $stop;
    leaf = new;
    leaf.bits = 8'h4z;
    if ($sformatf("%p", leaf) != "'{bits:'h4z}") $stop;
    link.child = leaf;
    h = new;
    h.link = link;
    link.child = null;
    if ($sformatf("%p", h) != "'{link:'{label_text:\"active\", value:'hZ, child:t::Leaf}}") $stop;
    if ($sformatf("%p", h.link) != "'{label_text:\"active\", value:'hZ, child:t::Leaf}") $stop;
    derived = new(7, 8'h4z);
    base_item = derived;
    item_link.child = base_item;
    if ($sformatf("%p", base_item) != "'{name:\"ok\", value:'h10, id:'h9, data:'h4z}") $stop;
    if ($sformatf("%p", item_link) != "'{descr:\"\", child:t::DerivedItem}") $stop;
    defaults = new;
    if ($sformatf("%p", defaults) != "'{id:'h9, data:'h3x}") $stop;
    // Read the initialized base before the last constructor changes it.
    changed = new(3);
    base_item = changed;
    if ($sformatf("%p", base_item) != "'{total:'h5, copied:'hzf, id:'h9, data:'h5x}") $stop;
    // The declaration's earlier inputs have already been narrowed and bound.
    takes = 7;
    answer = calculate(take());
    if (answer !== 19 || takes !== 8) $stop;
    answer = calculate(.a(takes++), .b(13));
    if (answer !== 21 || takes !== 9) $stop;
    scale = new;
    scale.bias = 5;
    answer = scale.adjust(takes++);
    if (answer !== 28 || takes !== 10) $stop;
    scale.bias = 2;
    answer = scale.adjust(take());
    if (answer !== 26 || takes !== 11) $stop;
    if (scale.keep(12'hf3z) !== 8'h3z) $stop;
    calculate(take());
    scale.adjust(takes++);
    if (takes !== 13) $stop;
    // Same object and override, different defaults at the three call sites.
    score_last = new;
    score_mid = score_last;
    score_base = score_mid;
    contract = score_base;
    if (contract.score(7) !== 80) $stop;
    takes = 7;
    answer = score_base.score(takes++);
    if (answer !== 78 || takes !== 8) $stop;
    answer = score_mid.score(takes++);
    if (answer !== 90 || takes !== 9) $stop;
    answer = score_last.score(takes++);
    if (answer !== 112 || takes !== 10) $stop;
    if (score_base.indirect(7) !== 78) $stop;
    if (score_base.echo_bits(8'hxz) !== 8'hxz) $stop;
    score_mid = new;
    score_base = score_mid;
    answer = score_base.score(take());
    if (answer !== 46 || takes !== 11) $stop;
    score_base = new;
    if (score_base.score(5) !== 14) $stop;
    takes = 3;
    task_acc = 10;
    task_other = 8;
    update(takes++);
    if (takes !== 4 || task_dest !== 16 || task_acc !== 23) $stop;
    update(.x(take()), .y(task_explicit), .z(task_other), .step(12));
    if (takes !== 5 || task_explicit !== 17 || task_other !== 20) $stop;
    if (task_dest !== 16 || task_acc !== 23) $stop;
    task_bits = 8'h3x;
    exchange_bits();
    if (task_saved !== 8'h3x || task_bits !== 8'hz5) $stop;
    task_owner = new;
    task_owner.adjust(takes++);
    if (takes !== 6 || task_owner.dest !== 25 || task_owner.acc !== 30) $stop;
    task_i = 0; task_j = 0;
    task_src[0] = 10; task_src[1] = 99;
    update_slot(3, task_dst[task_i++], task_src[task_j++]);
    if (task_i !== 1 || task_j !== 1 || task_dst[0] !== 13 ||
        task_src[0] !== 11 || task_src[1] !== 99) $stop;
    update_slot(task_i++);
    if (task_i !== 2 || task_dst[1] !== 100 || task_src[1] !== 100) $stop;
    task_bits = 0; task_i = 2;
    task_toggle(task_bits[task_i++]);
    if (task_i !== 3 || task_bits !== 4) $stop;
    task_child = new;
    task_base = task_child;
    task_other = 10;
    task_base.bump(takes++, task_explicit, task_other);
    if (takes !== 7 || task_explicit !== 26 || task_other !== 12) $stop;
    task_base.member_value = 5;
    task_other = 10;
    task_base.write_pair(task_base.member_value, task_base.member_value, task_other);
    if (task_base.member_value !== 7 || task_other !== 17) $stop;
    // The two refs see each other's changes, but inout starts with a copy.
    task_other = 5;
    task_base.write_pair(task_other, task_other, task_other);
    if (task_other !== 12) $stop;
    ref_bits = 8'h05;
    alter(ref_bits, ref_bits, ref_seen);
    if (ref_seen !== 8'b1xz00101 || ref_bits !== 8'b1xz0z11x) $stop;
    task_i = 0;
    task_src[0] = 10;
    task_src[1] = 10;
    relay(task_src[task_i++], task_src[0], answer);
    if (answer !== 23 || task_i !== 1 || task_src[0] !== 13 || task_src[1] !== 10) $stop;
    relay(task_src[0], task_src[1], answer);
    if (answer !== 28 || task_src[0] !== 15 || task_src[1] !== 11) $stop;
    task_other = 4;
    ref_defaults();
    if (task_other !== 9) $stop;
    answer = combine_refs(task_other, task_other, task_other);
    if (task_other !== 12 || answer !== 21) $stop;
    task_src[1] = 8;
    fixed_alias(task_src[1], task_src, task_src, answer);
    if (answer !== 20 || task_src[1] !== 14) $stop;
    packed_item = {8'hxz, 32'd30, 48'hzzxx_12ab_34cd};
    answer = combine_refs(packed_item.value, packed_item.value);
    if (answer !== 63 || packed_item !== {8'hxz, 32'd33, 48'hzzxx_12ab_34cd}) $stop;
    guarded_rows[1] = packed_item; guarded_rows[2] = 'z; guard_index = 1;
    answer = combine_refs(guarded_rows[guard_index++].value, guarded_rows[1].value);
    if (answer !== 69 || guard_index != 2 || guarded_rows[2] !== 'z ||
        guarded_rows[1] !== {8'hxz, 32'd36, 48'hzzxx_12ab_34cd}) $stop;
    takes = 31;
    chain = new(take());
    if (takes !== 32 || chain.bits !== 8'h20 || chain.result !== 4) $stop;
    counted = new(takes++);
    if (takes !== 33 || counted.bits !== 8'h20 || counted.result !== 37) $stop;
    chain = new(12'ha5z);
    if (chain.bits !== 8'h5z || chain.result !== 10) $stop;
    chain = new(.src(8'h2x), .lo(19));
    if (chain.bits !== 8'h2x || chain.result !== 21) $stop;
    implicit_chain = new;
    if (implicit_chain.bits !== 8'h3x || implicit_chain.result !== 6) $stop;
    explicit_chain = new(7, 8'h4z);
    if (explicit_chain.bits !== 8'h4z || explicit_chain.result !== 15) $stop;
    fixed_chain = new;
    if (fixed_chain.bits !== 8'h6z || fixed_chain.result !== 12) $stop;
    item.hi = 8'h3x;
    item.lo = 4'hz;
    if ($sformatf("%p %0h", item, item) != "'{hi:'h3x, lo:'hz} 3xz") $stop;
    item.hi = 8'h05;
    item.lo = 4'hc;
    if ($sformatf("%0p %0h", item, item) != "'{hi:'h5, lo:'hc} 5c") $stop;
    // Neither the word boundary nor a partial digit may discard unknown bits.
    wide_item.data = 68'hx123456789abcdefz;
    wide_item.mark = 3'b10x;
    if ($sformatf("%p", wide_item) != "'{data:'hx123456789abcdefz, mark:'hX}") $stop;
    if ($sformatf("%p", pairs[index++]) != "'{hi:'h1, lo:'h2}") $stop;
    if (index != 1) $stop;
    if (early !== 4'hd) $stop;
    if (quotient !== 4'bxxxx) $stop;
    if (member(ONE) !== 1'b1 || member(TWO) !== 1'b0 || member(XXX) !== 1'bx) $stop;
    if (same(ONE) !== 1'b1 || same() !== 1'bx) $stop;
    if ((4.0 inside {[4'd1:4'd2], [4'd3:4'd5]}) !== 1'b1) $stop;
    if ((2.5 inside {4'd2, [4'd3:4'd5]}) !== 1'b0) $stop;
    if ((2.5 > 4'd2) !== 1'b1 || (2.0 != 4'd2) !== 1'b0) $stop;
    if ($signed(4'hf) !== -1 || $unsigned(value) !== 4'd13) $stop;
    if ($bits(kept()) !== 7 || kept() !== 7'bx) $stop;
    $display("XVALUES_4STATE_OK");
    $finish;
  end
endmodule
