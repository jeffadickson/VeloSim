// Arrays that methods return, class constants of any type, maps with object keys, and members reached through another object.
`define CHECK(ok) if (!(ok)) begin $display("line %0d failed", `__LINE__); fails++; end
package lib;
  int fails;
  typedef enum {LOW, HIGH} level_e;
  typedef struct {string name; int value;} entry_t;
  typedef struct {int x, y;} point_t;
  class base; int id; function new(int n = 0); id = n; endfunction endclass
  function automatic base shared(); static base one = new(41); return one; endfunction

  class constants;
    localparam string TAG = {"class", "_", "constant"};
    localparam level_e START = HIGH;
    localparam int unsigned LIMIT = '1;
    localparam int WIDTH = 12;
    typedef bit [WIDTH-1:0] word_t;
    word_t w;
  endclass

  virtual class cache #(type KEY_T = int, type DATA_T = int);
    typedef DATA_T found_t[$];
    typedef KEY_T keys_t[$];
    pure virtual function found_t get(KEY_T key);
  endclass
  class node #(type KEY_T = int, type DATA_T = int); KEY_T key; DATA_T data; node #(KEY_T, DATA_T) prev, next; endclass
  class store #(type KEY_T = int, type DATA_T = int) extends cache #(KEY_T, DATA_T);
    typedef node #(KEY_T, DATA_T) node_t;
    node_t items[KEY_T];
    extern virtual function found_t get(KEY_T key);
    extern function keys_t keys();
    function void put(KEY_T key, DATA_T data); node_t n = new; n.key = key; n.data = data; items[key] = n; endfunction
  endclass
  function store::found_t store::get(store::KEY_T key);
    if (items.exists(key)) begin node_t n; n = items[key]; return '{n.data}; end
    return '{};
  endfunction
  function store::keys_t store::keys(); foreach (items[k]) keys.push_back(k); endfunction
  class handles extends store #(string, chandle);
    int kept;
    virtual function found_t get(string key); chandle tmp[$]; tmp = super.get(key); if (tmp.size() && tmp[0] == null) kept++; return tmp; endfunction
  endclass

  class settings; bit used[base]; string notes[base]; int order[string]; endclass
  class user;
    bit used[base]; bit running[process]; entry_t log_[$]; point_t points[$];
    function int through(settings s, base key); return s.used[key] + s.order["a"]; endfunction
    function string note(settings s, base key); return s.notes[key]; endfunction
    function int shared_id(); return shared().id; endfunction
    task track(); process p = process::self(); running[p] = 1; `CHECK(running.exists(p)) running.delete(p); endtask
    function lib::level_e level(); return lib::HIGH; endfunction
    function void entries();
      entry_t e;
      log_.push_back('{"b", 2}); log_.push_front('{"a", 1}); log_.insert(1, '{"m", 9}); log_.push_back('{"z", 7});
      `CHECK(log_.size() == 4 && log_[1].name == "m")
      log_.delete(1); e = log_.pop_front(); `CHECK(e.name == "a" && e.value == 1)
      e = log_.pop_back(); `CHECK(e.name == "z" && e.value == 7 && log_.size() == 1 && log_[0].name == "b")
    endfunction
  endclass

  typedef level_e levels_t[$]; typedef real reals_t[]; typedef chandle ptrs_t[2]; typedef int ints_t[$]; typedef string text_t[$]; typedef point_t points_t[$];
  class maker;
    function levels_t levels(); return '{HIGH, LOW, HIGH}; endfunction
    function reals_t reals(real r); reals = new[2]; reals[1] = r; endfunction
    function ptrs_t ptrs(); ptrs_t p; return p; endfunction
    function points_t points(int n); point_t p; p.x = n; p.y = n + 1; points.push_back(p); endfunction
    function ints_t pick(bit one); return one ? '{4} : '{}; endfunction
    function text_t words(bit one); return one ? '{"only"} : '{}; endfunction
  endclass
  function automatic int count(ints_t q); return q.size(); endfunction
endpackage
module t;
  import lib::*;
  initial begin
    handles h; store #(int, string) s; store #(string, int) n; chandle c[$]; string text[$]; int ints[$]; user u; settings other; base key; maker m; constants k;
    levels_t levels; reals_t reals; ptrs_t ptrs; points_t points;
    h = new; s = new; n = new; u = new; other = new; key = new(3); m = new; k = new;
    h.put("a", null); s.put(3, "text"); n.put("z", 7);
    c = h.get("a"); `CHECK(c.size() == 1 && h.kept == 1) c = h.get("b"); `CHECK(c.size() == 0)
    text = s.get(3); `CHECK(text.size() == 1 && text[0] == "text") text = s.get(4); `CHECK(text.size() == 0)
    ints = n.get("z"); `CHECK(ints.size() == 1 && ints[0] == 7) text = n.keys(); `CHECK(text.size() == 1 && text[0] == "z")

    `CHECK(constants::TAG == "class_constant" && constants::START == HIGH && constants::LIMIT == 32'hffff_ffff && $bits(k.w) == 12)

    // The reader's own member of the same name must not answer.
    other.used[key] = 1; other.order["a"] = 5; other.notes[key] = "other"; u.used[key] = 0;
    `CHECK(u.through(other, key) == 6 && u.note(other, key) == "other" && u.shared_id() == 41 && u.level() == HIGH)
    u.entries(); u.track();

    levels = m.levels(); `CHECK(levels.size() == 3 && levels[0] == HIGH && levels[1] == LOW)
    reals = m.reals(2.5); `CHECK(reals.size() == 2 && reals[1] == 2.5)
    ptrs = m.ptrs(); `CHECK(ptrs[1] == null)
    points = m.points(8); `CHECK(points.size() == 1 && points[0].y == 9)
    ints = m.pick(1); `CHECK(ints.size() == 1 && ints[0] == 4) ints = m.pick(0); `CHECK(ints.size() == 0)
    text = m.words(1); `CHECK(text.size() == 1 && text[0] == "only") text = m.words(0); `CHECK(text.size() == 0)
    `CHECK(count('{}) == 0 && count('{7}) == 1)
    ints = levels.size() == 3 ? '{9} : '{}; `CHECK(ints.size() == 1 && ints[0] == 9) ints = levels.size() == 0 ? '{9} : '{}; `CHECK(ints.size() == 0)
    if (fails == 0) $display("LIBRESULTS_OK");
    $finish;
  end
endmodule
