// Two agents under a virtual sequencer: arbitration, lock and grab, pipelined responses, sequence library, overrides, callbacks.
package seq_pkg;
  import uvm_pkg::*;
  typedef enum bit [1:0] {IDLE, LOAD, STORE, SWAP} op_e;

  class op_item extends uvm_sequence_item;
    rand op_e op; rand bit [15:0] data; rand bit [3:0] tag; string who; bit [15:0] result;
    constraint c_tag { tag < 15; }
    constraint c_op { op dist {LOAD := 4, STORE := 4, SWAP := 1}; op != IDLE; }
    constraint c_data { op == SWAP -> data > 16'h8000; solve op before data; }
    `uvm_object_utils_begin(op_item)
      `uvm_field_enum(op_e, op, UVM_ALL_ON)
      `uvm_field_int(data, UVM_ALL_ON | UVM_HEX)
      `uvm_field_int(tag, UVM_ALL_ON | UVM_DEC)
      `uvm_field_string(who, UVM_ALL_ON | UVM_NOCOMPARE)
    `uvm_object_utils_end
    function new(string name = "op_item"); super.new(name); endfunction
  endclass

  class marked_item extends op_item;
    `uvm_object_utils(marked_item)
    function new(string name = "marked_item"); super.new(name); endfunction
    function void post_randomize(); super.post_randomize(); tag = 4'hf; endfunction
  endclass

  typedef uvm_sequencer #(op_item) op_sequencer;
  typedef class op_driver;

  virtual class drv_cb extends uvm_callback;
    function new(string name = "drv_cb"); super.new(name); endfunction
    pure virtual task before_drive(op_driver drv, op_item t);
    virtual function bit drop(op_item t); return 0; endfunction
  endclass

  class log_cb extends drv_cb;
    `uvm_object_utils(log_cb)
    int calls;
    function new(string name = "log_cb"); super.new(name); endfunction
    virtual task before_drive(op_driver drv, op_item t); calls++; #1; endtask
    virtual function bit drop(op_item t); return t.who == "dropped"; endfunction
  endclass

  class op_driver extends uvm_driver #(op_item);
    `uvm_component_utils(op_driver)
    `uvm_register_cb(op_driver, drv_cb)
    string order[$]; int drops; int marked; uvm_analysis_port #(op_item) ap;
    function new(string name, uvm_component parent); super.new(name, parent); ap = new("ap", this); endfunction
    function bit dropped(op_item t);
      `uvm_do_callbacks_exit_on(op_driver, drv_cb, drop(t), 1)
      return 0;
    endfunction
    virtual task run_phase(uvm_phase phase);
      op_item t, r;
      forever begin
        seq_item_port.get(t);
        `uvm_do_callbacks(op_driver, drv_cb, before_drive(this, t))
        if (dropped(t)) drops++;
        if (t.tag == 4'hf) marked++;
        order.push_back(t.who); #10;
        $cast(r, t.clone()); r.set_id_info(t); r.result = ~t.data; ap.write(r);
        seq_item_port.put(r);
      end
    endtask
  endclass

  class op_agent extends uvm_agent;
    `uvm_component_utils(op_agent)
    op_sequencer sqr; op_driver drv;
    function new(string name, uvm_component parent); super.new(name, parent); endfunction
    virtual function void build_phase(uvm_phase phase);
      super.build_phase(phase); sqr = op_sequencer::type_id::create("sqr", this); drv = op_driver::type_id::create("drv", this);
    endfunction
    virtual function void connect_phase(uvm_phase phase); drv.seq_item_port.connect(sqr.seq_item_export); endfunction
  endclass

  class burst_seq extends uvm_sequence #(op_item);
    `uvm_object_utils(burst_seq)
    rand int unsigned count; string label = "burst"; bit use_lock, use_grab; int good;
    constraint c_count { soft count == 4; }
    function new(string name = "burst_seq"); super.new(name); endfunction
    virtual task body();
      if (use_lock) lock(); if (use_grab) grab();
      repeat (count) begin
        `uvm_create(req)
        start_item(req);
        if (!req.randomize()) `uvm_error("RAND", "item")
        req.who = label;
        finish_item(req);
        get_response(rsp, req.get_transaction_id());
        if (rsp.result == ~req.data) good++; else `uvm_error("RSP", "wrong response")
      end
      if (use_lock) unlock(); if (use_grab) ungrab();
    endtask
  endclass

  class macro_seq extends uvm_sequence #(op_item);
    `uvm_object_utils(macro_seq)
    int answers;
    function new(string name = "macro_seq"); super.new(name); endfunction
    virtual function void response_handler(uvm_sequence_item response); answers++; endfunction
    virtual task body();
      use_response_handler(1);
      `uvm_do(req, get_sequencer(), -1, { op == STORE; data == 16'h1234; })
      if (req.data != 16'h1234 || req.op != STORE) `uvm_error("DOWITH", req.sprint())
      `uvm_do(req, get_sequencer(), 300, { op == SWAP; })
      if (req.data <= 16'h8000) `uvm_error("SWAP", req.sprint())
      wait (answers == 2);
    endtask
  endclass

  class op_library extends uvm_sequence_library #(op_item);
    `uvm_object_utils(op_library)
    `uvm_sequence_library_utils(op_library)
    function new(string name = "op_library");
      super.new(name); init_sequence_library();
    endfunction
  endclass

  class lib_a extends burst_seq;
    `uvm_object_utils(lib_a)
    `uvm_add_to_seq_lib(lib_a, op_library)
    static int runs;
    function new(string name = "lib_a"); super.new(name); label = "lib_a"; endfunction
    virtual task pre_body(); super.pre_body(); endtask
    virtual task body(); runs++; super.body(); endtask
  endclass
  class lib_b extends burst_seq;
    `uvm_object_utils(lib_b)
    `uvm_add_to_seq_lib(lib_b, op_library)
    static int runs;
    function new(string name = "lib_b"); super.new(name); label = "lib_b"; endfunction
    virtual task body(); runs++; super.body(); endtask
  endclass

  class top_sequencer extends uvm_sequencer;
    `uvm_component_utils(top_sequencer)
    op_sequencer left, right;
    function new(string name, uvm_component parent); super.new(name, parent); endfunction
  endclass

  class top_seq extends uvm_sequence;
    `uvm_object_utils(top_seq)
    `uvm_declare_p_sequencer(top_sequencer)
    int total;
    function new(string name = "top_seq"); super.new(name); endfunction
    virtual task body();
      burst_seq a, b, c; macro_seq m; burst_seq many[3];
      `uvm_create(a, p_sequencer.left) `uvm_create(b, p_sequencer.right) c = burst_seq::type_id::create("c");
      if (!a.randomize() with { count == 6; }) `uvm_error("RAND", "a")
      if (!b.randomize()) `uvm_error("RAND", "b")
      a.label = "a"; b.label = "b"; c.label = "c"; c.count = 3; c.use_lock = 1;
      fork a.start(p_sequencer.left, this); b.start(p_sequencer.right, this); begin #5; c.start(p_sequencer.left, this); end join
      total += a.good + b.good + c.good;
      foreach (many[i]) begin many[i] = new($sformatf("many%0d", i)); many[i].count = 3; many[i].label = $sformatf("p%0d", i); end
      p_sequencer.right.set_arbitration(UVM_SEQ_ARB_STRICT_FIFO);
      foreach (many[i]) fork automatic int k = i; many[k].start(p_sequencer.right, this, 100 * (k + 1)); join_none
      wait fork;
      foreach (many[i]) total += many[i].good;
      m = macro_seq::type_id::create("m"); m.start(p_sequencer.left, this);
      total += m.answers;
    endtask
  endclass

  class seq_test extends uvm_test;
    `uvm_component_utils(seq_test)
    op_agent left, right; top_sequencer vsqr; log_cb cb; uvm_tlm_analysis_fifo #(op_item) seen; op_library lib;
    function new(string name, uvm_component parent); super.new(name, parent); endfunction
    virtual function void build_phase(uvm_phase phase);
      super.build_phase(phase);
      left = op_agent::type_id::create("left", this); right = op_agent::type_id::create("right", this);
      vsqr = top_sequencer::type_id::create("vsqr", this); seen = new("seen", this);
      op_item::type_id::set_inst_override(marked_item::get_type(), "*.s.b.*");
    endfunction
    virtual function void connect_phase(uvm_phase phase);
      vsqr.left = left.sqr; vsqr.right = right.sqr; left.drv.ap.connect(seen.analysis_export); right.drv.ap.connect(seen.analysis_export);
      cb = new("cb"); uvm_callbacks#(op_driver, drv_cb)::add(left.drv, cb);
    endfunction
    virtual task run_phase(uvm_phase phase);
      top_seq s = top_seq::type_id::create("s"); burst_seq d = new("d");
      phase.raise_objection(this);
      s.start(vsqr);
      if (s.total != 6 + 4 + 3 + 9 + 2) `uvm_error("TOTAL", $sformatf("%0d", s.total))
      d.label = "dropped"; d.count = 2; d.start(left.sqr);
      lib = op_library::type_id::create("lib"); lib.selection_mode = UVM_SEQ_LIB_RANDC; lib.min_random_count = 4; lib.max_random_count = 4;
      if (!lib.randomize()) `uvm_error("RAND", "library")
      lib.start(left.sqr);
      phase.drop_objection(this);
    endtask
    virtual function void check_phase(uvm_phase phase);
      string order; int first_c, last_c; string head[$];
      foreach (left.drv.order[i]) begin if (left.drv.order[i] == "c") begin if (first_c == 0) first_c = i; last_c = i; end order = {order, left.drv.order[i], " "}; end
      `uvm_info("LEFT", order, UVM_LOW)
      if (last_c - first_c != 2) `uvm_error("LOCK", "the locked sequence was interrupted")
      head = right.drv.order[4:12]; order = "";
      foreach (head[i]) order = {order, head[i], " "};
      `uvm_info("RIGHT", order, UVM_LOW)
      if (left.drv.drops != 2) `uvm_error("DROP", $sformatf("%0d", left.drv.drops))
      if (cb.calls != left.drv.order.size()) `uvm_error("CB", $sformatf("%0d calls", cb.calls))
      if (right.drv.marked != 4) `uvm_error("OVR", $sformatf("%0d marked", right.drv.marked))
      if (lib_a::runs != 2 || lib_b::runs != 2) `uvm_error("LIB", $sformatf("%0d %0d", lib_a::runs, lib_b::runs))
      if (seen.used() != left.drv.order.size() + right.drv.order.size()) `uvm_error("SEEN", $sformatf("%0d", seen.used()))
    endfunction
    virtual function void report_phase(uvm_phase phase);
      `uvm_info("DONE", $sformatf("%0d items", seen.used()), UVM_LOW)
      if (uvm_report_server::get_server().get_severity_count(UVM_ERROR) == 0) $display("** UVM TEST PASSED **");
    endfunction
  endclass
endpackage
module top;
  import uvm_pkg::*; import seq_pkg::*;
  initial run_test("seq_test");
endmodule
