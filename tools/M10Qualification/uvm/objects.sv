// Data objects and utilities: field macros, copy, compare, print, pack, pools, events, barriers, heartbeat, report catcher.
package obj_pkg;
  import uvm_pkg::*;
  typedef enum int {RED = 1, GREEN = 5, BLUE = 9} color_e;

  class leaf extends uvm_object;
    int id; string name_text;
    `uvm_object_utils_begin(leaf)
      `uvm_field_int(id, UVM_DEFAULT | UVM_DEC)
      `uvm_field_string(name_text, UVM_DEFAULT)
    `uvm_object_utils_end
    function new(string name = "leaf"); super.new(name); endfunction
  endclass

  class tree extends uvm_object;
    bit [6:0] small_bits; longint big; color_e color; string text; real ratio; leaf child; time when_seen;
    int fixed[3]; byte bytes[]; int queue[$]; string names[$]; leaf leaves[$]; color_e colors[];
    int by_name[string]; string by_index[int]; bit [99:0] wide; event ev;
    `uvm_object_utils_begin(tree)
      `uvm_field_int(small_bits, UVM_DEFAULT | UVM_BIN)
      `uvm_field_int(big, UVM_DEFAULT)
      `uvm_field_enum(color_e, color, UVM_DEFAULT)
      `uvm_field_string(text, UVM_DEFAULT)
      `uvm_field_real(ratio, UVM_DEFAULT | UVM_NOPACK)
      `uvm_field_object(child, UVM_DEFAULT)
      `uvm_field_int(when_seen, UVM_DEFAULT | UVM_TIME)
      `uvm_field_sarray_int(fixed, UVM_DEFAULT)
      `uvm_field_array_int(bytes, UVM_DEFAULT)
      `uvm_field_queue_int(queue, UVM_DEFAULT | UVM_DEC)
      `uvm_field_queue_string(names, UVM_DEFAULT)
      `uvm_field_queue_object(leaves, UVM_DEFAULT)
      `uvm_field_array_enum(color_e, colors, UVM_DEFAULT)
      `uvm_field_aa_int_string(by_name, UVM_DEFAULT | UVM_NOPACK)
      `uvm_field_aa_string_int(by_index, UVM_DEFAULT | UVM_NOPACK)
      `uvm_field_int(wide, UVM_DEFAULT)
    `uvm_object_utils_end
    function new(string name = "tree"); super.new(name); endfunction
    function void fill();
      small_bits = 7'h55; big = -64'd3; color = GREEN; text = "some text"; ratio = 2.5; when_seen = 40;
      child = new("child"); child.id = 7; child.name_text = "seven";
      foreach (fixed[i]) fixed[i] = 10 * i; bytes = new[5]; foreach (bytes[i]) bytes[i] = i - 2;
      queue = '{3, 1, 2}; names = '{"x", "yy", "zzz"}; colors = new[2]; colors[0] = RED; colors[1] = BLUE;
      for (int i = 0; i < 3; i++) begin leaf l = new($sformatf("l%0d", i)); l.id = i; l.name_text = {"leaf", string'(8'("0" + i))}; leaves.push_back(l); end
      by_name["one"] = 1; by_name["two"] = 2; by_index[5] = "five"; by_index[-1] = "minus"; wide = {4'h9, 96'h0123_4567_89ab_cdef_0011_2233};
    endfunction
  endclass

  // Written by hand, without field macros.
  class packet extends uvm_object;
    `uvm_object_utils(packet)
    bit [3:0] kind; byte payload[$]; string note;
    function new(string name = "packet"); super.new(name); endfunction
    virtual function void do_copy(uvm_object rhs);
      packet p; super.do_copy(rhs); $cast(p, rhs); kind = p.kind; payload = p.payload; note = p.note;
    endfunction
    virtual function bit do_compare(uvm_object rhs, uvm_comparer comparer);
      packet p; if (!$cast(p, rhs)) return 0;
      return super.do_compare(rhs, comparer) && comparer.compare_field_int("kind", kind, p.kind, 4) && payload == p.payload && comparer.compare_string("note", note, p.note);
    endfunction
    virtual function void do_pack(uvm_packer packer);
      super.do_pack(packer); packer.pack_field_int(kind, 4); packer.pack_field_int(payload.size(), 32);
      foreach (payload[i]) packer.pack_field_int(payload[i], 8); packer.pack_string(note);
    endfunction
    virtual function void do_unpack(uvm_packer packer);
      int n; super.do_unpack(packer); kind = packer.unpack_field_int(4); n = packer.unpack_field_int(32); payload.delete();
      repeat (n) payload.push_back(packer.unpack_field_int(8)); note = packer.unpack_string();
    endfunction
    virtual function void do_print(uvm_printer printer);
      super.do_print(printer); printer.print_field_int("kind", kind, 4, UVM_HEX); printer.print_string("note", note);
      printer.print_array_header("payload", payload.size(), "byte"); foreach (payload[i]) printer.print_field_int($sformatf("[%0d]", i), payload[i], 8, UVM_DEC, "["); printer.print_array_footer();
    endfunction
    virtual function string convert2string(); return $sformatf("kind=%0h size=%0d note=%s", kind, payload.size(), note); endfunction
  endclass

  class quiet extends uvm_report_catcher;
    int demoted, seen;
    function new(string name = "quiet"); super.new(name); endfunction
    virtual function action_e catch();
      if (get_id() == "MISCMP") return CAUGHT;
      if (get_severity() == UVM_ERROR && get_id() == "EXPECTED") begin demoted++; set_severity(UVM_INFO); set_message({"expected: ", get_message()}); end
      if (get_severity() == UVM_WARNING && get_id() == "SILENT") begin seen++; return CAUGHT; end
      return THROW;
    endfunction
  endclass

  class beater extends uvm_component;
    `uvm_component_utils(beater)
    uvm_callbacks_objection obj; int period = 5;
    function new(string name, uvm_component parent); super.new(name, parent); endfunction
    virtual task run_phase(uvm_phase phase); repeat (20) begin #(period); obj.raise_objection(this); obj.drop_objection(this); end endtask
  endclass

  `define CHECK(cond) if (!(cond)) `uvm_error("CHECK", $sformatf("failed on line %0d", `__LINE__))

  class obj_test extends uvm_test;
    `uvm_component_utils(obj_test)
    quiet catcher; beater one, two; uvm_callbacks_objection beat; uvm_heartbeat hb; int limit;
    function new(string name, uvm_component parent); super.new(name, parent); endfunction
    virtual function void build_phase(uvm_phase phase);
      super.build_phase(phase);
      beat = new("beat"); one = beater::type_id::create("one", this); two = beater::type_id::create("two", this); one.obj = beat; two.obj = beat;
      hb = new("hb", this, beat);
    endfunction

    function void objects();
      tree a = new("a"), b = new("b"), c; uvm_object o; byte unsigned stream[]; bit bits[]; int unsigned ints[]; string text; int size;
      a.fill();
      b.copy(a); `CHECK(b.compare(a)) `CHECK(b.child != a.child && b.child.id == 7) `CHECK(b.leaves.size() == 3 && b.leaves[2].name_text == "leaf2")
      `CHECK(b.by_name["two"] == 2 && b.by_index[-1] == "minus") `CHECK(b.queue[0] == 3 && b.names[2] == "zzz")
      o = a.clone(); `CHECK($cast(c, o)) `CHECK(c.get_name() == "a" && c.get_type_name() == "tree")
      c.queue[1] = 99; `CHECK(!c.compare(a)) c.queue[1] = 1; `CHECK(c.compare(a)) c.leaves[1].id = 50; `CHECK(!c.compare(a))
      c.leaves[1].id = 1; c.wide[98] = !c.wide[98]; `CHECK(!c.compare(a))
      size = a.pack_bytes(stream); `CHECK(size > 0) c = new("c"); c.child = new("child"); for (int i = 0; i < 3; i++) begin leaf l = new($sformatf("l%0d", i)); c.leaves.push_back(l); end
      `CHECK(c.unpack_bytes(stream) > 0)
      `CHECK(c.small_bits == 7'h55 && c.big == -3 && c.color == GREEN && c.text == "some text" && c.wide == a.wide)
      `CHECK(c.fixed[2] == 20 && c.bytes.size() == 5 && c.bytes[0] == -2 && c.names[1] == "yy" && c.colors[1] == BLUE && c.child.name_text == "seven")
      void'(a.pack(bits)); void'(a.pack_ints(ints)); `CHECK(ints.size() == (bits.size() + 31) / 32)
      text = a.sprint(); `CHECK(uvm_is_match("*some text*", text)) `CHECK(uvm_is_match("*GREEN*", text)) `CHECK(uvm_is_match("*yy*", text))
      $display("%s", text); $display("%s", a.sprint(uvm_line_printer::get_default())); $display("%s", a.sprint(uvm_tree_printer::get_default()));
    endfunction

    function void packets();
      packet p = new("p"), q = new("q"); byte unsigned stream[];
      p.kind = 4'hb; p.note = "hand written"; for (int i = 0; i < 6; i++) p.payload.push_back(i * i);
      void'(p.pack_bytes(stream)); void'(q.unpack_bytes(stream)); `CHECK(q.compare(p)) `CHECK(q.note == "hand written" && q.payload[5] == 25)
      q.note = "other"; `CHECK(!q.compare(p)) q.copy(p); `CHECK(q.compare(p)) `CHECK(q.convert2string() == "kind=b size=6 note=hand written")
      p.print();
    endfunction

    function void containers();
      uvm_pool #(string, int) pool = new("pool"); uvm_queue #(string) q = new("q"); uvm_object_string_pool #(leaf) leaves = new("leaves"); string key; int n;
      pool.add("b", 2); pool.add("a", 1); pool.add("c", 3); `CHECK(pool.num() == 3 && pool.exists("a") && !pool.exists("z"))
      if (pool.first(key)) do n = n * 10 + pool.get(key); while (pool.next(key)); `CHECK(n == 123)
      pool.delete("a"); `CHECK(pool.num() == 2)
      q.push_back("two"); q.push_front("one"); q.insert(1, "three"); `CHECK(q.size() == 3 && q.get(1) == "three") `CHECK(q.pop_front() == "one" && q.pop_back() == "two")
      leaves.get("x").id = 4; `CHECK(leaves.get("x").id == 4 && leaves.num() == 1)
      uvm_resource_db#(int)::set("scope.*", "limit", 42); `CHECK(uvm_resource_db#(int)::read_by_name("scope.a", "limit", limit) && limit == 42)
      `CHECK(!uvm_resource_db#(int)::read_by_name("other", "limit", limit))
      uvm_config_db#(string)::set(this, "on*", "greeting", "hello"); `CHECK(uvm_config_db#(string)::get(one, "", "greeting", key) && key == "hello") `CHECK(!uvm_config_db#(string)::get(two, "", "greeting", key))
    endfunction

    function void factory_checks();
      uvm_factory f = uvm_factory::get(); uvm_object o; leaf l;
      o = f.create_object_by_name("leaf", get_full_name(), "made"); `CHECK($cast(l, o) && l.get_name() == "made")
      `CHECK(f.find_wrapper_by_name("tree") != null) `CHECK(uvm_is_match("top*x", "top.a.x") && !uvm_is_match("top?x", "top.a.x"))
    endfunction

    task events();
      uvm_event #(uvm_object) e = new("e"); uvm_barrier bar = new("bar", 3); leaf l = new("sent"); uvm_object got; int arrived; time t0 = $time; uvm_event ge;
      l.id = 77;
      fork
        begin e.wait_trigger_data(got); `CHECK(got == l) `CHECK($time == t0 + 7) end
        begin #7; e.trigger(l); end
      join
      `CHECK(e.is_on() && e.get_trigger_time() == t0 + 7) e.reset(); `CHECK(e.is_off())
      for (int i = 0; i < 3; i++) fork automatic int k = i; begin #(k * 4); bar.wait_for(); arrived++; `CHECK($time == t0 + 15) end join_none
      #12 `CHECK(arrived == 3 || $time == t0 + 19) wait fork;
      ge = uvm_event_pool::get_global("shared"); fork begin #3; ge.trigger(); end join_none ge.wait_ptrigger(); `CHECK($time == t0 + 22)
    endtask

    virtual task run_phase(uvm_phase phase);
      uvm_event #(uvm_object) hb_event = new("hb_event"); uvm_component watched[$];
      phase.raise_objection(this);
      catcher = new("catcher"); uvm_report_cb::add(null, catcher);
      objects(); packets(); containers(); factory_checks();
      watched.push_back(one); watched.push_back(two); void'(hb.set_mode(UVM_ALL_ACTIVE)); hb.set_heartbeat(hb_event, watched); hb.start(hb_event);
      fork repeat (6) begin hb_event.trigger(); #12; end events(); join
      hb.stop();
      `uvm_error("EXPECTED", "this one is lowered to a message") `uvm_warning("SILENT", "never shown")
      `CHECK(catcher.demoted == 1 && catcher.seen == 1)
      set_report_verbosity_level_hier(UVM_NONE); `uvm_info("HIDDEN", "** must not be shown **", UVM_LOW) set_report_verbosity_level_hier(UVM_MEDIUM);
      set_report_id_action("DOWN", UVM_NO_ACTION); `uvm_error("DOWN", "no action")
      phase.drop_objection(this);
    endtask
    virtual function void report_phase(uvm_phase phase);
      uvm_report_server s = uvm_report_server::get_server();
      `CHECK(s.get_id_count("EXPECTED") == 1 && s.get_id_count("HIDDEN") == 0)
      if (s.get_severity_count(UVM_ERROR) == 0) $display("** UVM TEST PASSED **");
    endfunction
  endclass
endpackage
module top;
  import uvm_pkg::*; import obj_pkg::*;
  initial run_test("obj_test");
endmodule
