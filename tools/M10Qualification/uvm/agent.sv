// One agent with a sequencer, driver and monitor, a scoreboard, config_db, a factory override and constraints.
interface bus_if(input logic clk);
  logic valid; logic [7:0] addr; logic [31:0] data; logic [31:0] sum;
endinterface
module dut(input logic clk, input logic valid, input logic [7:0] addr, input logic [31:0] data, output logic [31:0] sum);
  initial sum = 0;
  always_ff @(posedge clk) if (valid) sum <= sum + data + {24'd0, addr};
endmodule
package my_pkg;
  import uvm_pkg::*;
  class item extends uvm_sequence_item;
    rand bit [7:0] addr; rand bit [31:0] data; rand int unsigned gap; string tag = "none";
    constraint c_addr { addr inside {[8'h10:8'h1f]}; }
    constraint c_gap { gap < 3; }
    `uvm_object_utils_begin(item)
      `uvm_field_int(addr, UVM_ALL_ON)
      `uvm_field_int(data, UVM_ALL_ON)
      `uvm_field_string(tag, UVM_ALL_ON)
    `uvm_object_utils_end
    function new(string name = "item"); super.new(name); endfunction
  endclass
  class small_item extends item;
    constraint c_small { data < 100; }
    `uvm_object_utils(small_item)
    function new(string name = "small_item"); super.new(name); endfunction
  endclass
  class my_seq extends uvm_sequence #(item);
    `uvm_object_utils(my_seq)
    int n = 5;
    function new(string name = "my_seq"); super.new(name); endfunction
    virtual task body();
      for (int i = 0; i < n; i++) begin
        req = item::type_id::create($sformatf("req%0d", i));
        start_item(req);
        if (!req.randomize()) `uvm_error("SEQ", "randomize failed")
        req.tag = $sformatf("tag_number_%0d", i);
        finish_item(req);
      end
    endtask
  endclass
  class my_driver extends uvm_driver #(item);
    `uvm_component_utils(my_driver)
    virtual bus_if vif;
    function new(string name, uvm_component parent); super.new(name, parent); endfunction
    virtual function void build_phase(uvm_phase phase);
      super.build_phase(phase);
      if (!uvm_config_db#(virtual bus_if)::get(this, "", "vif", vif)) `uvm_fatal("NOVIF", "no virtual interface")
    endfunction
    virtual task run_phase(uvm_phase phase);
      vif.valid <= 0;
      forever begin
        seq_item_port.get_next_item(req);
        repeat (req.gap) @(posedge vif.clk);
        @(negedge vif.clk); vif.valid <= 1; vif.addr <= req.addr; vif.data <= req.data;
        @(negedge vif.clk); vif.valid <= 0;
        seq_item_port.item_done();
      end
    endtask
  endclass
  class my_monitor extends uvm_monitor;
    `uvm_component_utils(my_monitor)
    virtual bus_if vif; uvm_analysis_port #(item) ap;
    function new(string name, uvm_component parent); super.new(name, parent); endfunction
    virtual function void build_phase(uvm_phase phase);
      super.build_phase(phase); ap = new("ap", this);
      if (!uvm_config_db#(virtual bus_if)::get(this, "", "vif", vif)) `uvm_fatal("NOVIF", "no virtual interface")
    endfunction
    virtual task run_phase(uvm_phase phase);
      forever begin
        @(posedge vif.clk);
        if (vif.valid) begin item t = item::type_id::create("t"); t.addr = vif.addr; t.data = vif.data; ap.write(t); end
      end
    endtask
  endclass
  class my_sb extends uvm_scoreboard;
    `uvm_component_utils(my_sb)
    uvm_analysis_imp #(item, my_sb) imp; int count; bit [31:0] total; bit tiny = 1; bit in_range = 1;
    function new(string name, uvm_component parent); super.new(name, parent); endfunction
    virtual function void build_phase(uvm_phase phase); super.build_phase(phase); imp = new("imp", this); endfunction
    virtual function void write(item t);
      count++; total += t.data + t.addr; if (t.data >= 100) tiny = 0; if (!(t.addr inside {[8'h10:8'h1f]})) in_range = 0;
    endfunction
  endclass
  class my_agent extends uvm_agent;
    `uvm_component_utils(my_agent)
    my_driver drv; my_monitor mon; uvm_sequencer #(item) sqr;
    function new(string name, uvm_component parent); super.new(name, parent); endfunction
    virtual function void build_phase(uvm_phase phase);
      super.build_phase(phase);
      mon = my_monitor::type_id::create("mon", this);
      if (get_is_active() == UVM_ACTIVE) begin
        drv = my_driver::type_id::create("drv", this); sqr = uvm_sequencer#(item)::type_id::create("sqr", this);
      end
    endfunction
    virtual function void connect_phase(uvm_phase phase); drv.seq_item_port.connect(sqr.seq_item_export); endfunction
  endclass
  class my_env extends uvm_env;
    `uvm_component_utils(my_env)
    my_agent agent; my_sb sb;
    function new(string name, uvm_component parent); super.new(name, parent); endfunction
    virtual function void build_phase(uvm_phase phase);
      super.build_phase(phase); agent = my_agent::type_id::create("agent", this); sb = my_sb::type_id::create("sb", this);
    endfunction
    virtual function void connect_phase(uvm_phase phase); agent.mon.ap.connect(sb.imp); endfunction
  endclass
  class my_test extends uvm_test;
    `uvm_component_utils(my_test)
    my_env env; virtual bus_if vif; int n;
    function new(string name, uvm_component parent); super.new(name, parent); endfunction
    virtual function void build_phase(uvm_phase phase);
      super.build_phase(phase);
      item::type_id::set_type_override(small_item::get_type());
      if (!uvm_config_db#(virtual bus_if)::get(this, "", "vif", vif)) `uvm_fatal("NOVIF", "no virtual interface")
      if (!uvm_config_db#(int)::get(this, "", "n", n)) `uvm_error("CFG", "n missing")
      env = my_env::type_id::create("env", this);
    endfunction
    virtual function void end_of_elaboration_phase(uvm_phase phase); uvm_root::get().print_topology(); endfunction
    virtual task run_phase(uvm_phase phase);
      my_seq seq = my_seq::type_id::create("seq");
      item a, b; uvm_object o;
      phase.raise_objection(this, "run");
      a = new("a"); a.addr = 8'h12; a.data = 32'hdeadbeef; a.tag = "a rather long tag"; o = a.clone(); 
      if (!$cast(b, o)) `uvm_error("CAST", "clone is not an item")
      if (!a.compare(b)) `uvm_error("CMP", "clone differs")
      b.print();
      seq.n = n; seq.start(env.agent.sqr);
      repeat (3) @(posedge vif.clk);
      phase.drop_objection(this, "run");
    endtask
    virtual function void check_phase(uvm_phase phase);
      if (env.sb.count != n) `uvm_error("CNT", $sformatf("count %0d, expected %0d", env.sb.count, n))
      if (env.sb.total != vif.sum) `uvm_error("SUM", $sformatf("sum %0h, dut %0h", env.sb.total, vif.sum))
      if (!env.sb.tiny) `uvm_error("OVR", "factory override not used")
      if (!env.sb.in_range) `uvm_error("RNG", "address out of range")
    endfunction
    virtual function void report_phase(uvm_phase phase);
      `uvm_info("DONE", $sformatf("%0d items, sum matches: %0d", env.sb.count, env.sb.total == vif.sum), UVM_LOW)
      if (uvm_report_server::get_server().get_severity_count(UVM_ERROR) == 0) $display("** UVM TEST PASSED **");
    endfunction
  endclass
endpackage
module top;
  import uvm_pkg::*; import my_pkg::*;
  logic clk = 0; always #5 clk = ~clk;
  bus_if bus(clk);
  dut u(.clk(clk), .valid(bus.valid), .addr(bus.addr), .data(bus.data), .sum(bus.sum));
  initial begin
    uvm_config_db#(virtual bus_if)::set(null, "*", "vif", bus);
    uvm_config_db#(int)::set(null, "uvm_test_top", "n", 7);
    run_test("my_test");
  end
endmodule
