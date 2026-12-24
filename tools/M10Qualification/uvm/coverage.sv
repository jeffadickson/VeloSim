// A coverage collector: a uvm_subscriber with a covergroup that is sampled with each item.
// Three items give op 0..2 and addr 0, 100 and 200.
package coverage_pkg;
  import uvm_pkg::*;
class item extends uvm_sequence_item;
  rand bit [1:0] op; rand bit [7:0] addr;
  `uvm_object_utils(item)
  function new(string name = "item"); super.new(name); endfunction
endclass
class coverage extends uvm_subscriber #(item);
  `uvm_component_utils(coverage)
  item tr;
  covergroup cg with function sample(item i);
    option.per_instance = 1;
    op: coverpoint i.op { bins each[] = {[0:3]}; }
    addr: coverpoint i.addr { bins low = {[0:127]}; bins high = {[128:255]}; }
    both: cross op, addr;
  endgroup
  function new(string name, uvm_component parent); super.new(name, parent); cg = new; cg.set_inst_name({get_full_name(), ".cg"}); endfunction
  function void write(item t); cg.sample(t); endfunction
  function void near(string what, real got, real want);
    if (got - want > 0.001 || want - got > 0.001) `uvm_error("COV", $sformatf("%s got %0f, expected %0f", what, got, want))
  endfunction
  function void check_phase(uvm_phase phase);
    near("op", cg.op.get_inst_coverage(), 75);
    near("addr", cg.addr.get_inst_coverage(), 100);
    near("both", cg.both.get_inst_coverage(), 37.5);
    near("cg", cg.get_inst_coverage(), (75 + 100 + 37.5) / 3);
    near("cg type", cg::get_coverage(), cg.get_inst_coverage());
  endfunction
endclass
class producer extends uvm_component;
  `uvm_component_utils(producer)
  uvm_analysis_port #(item) ap;
  function new(string name, uvm_component parent); super.new(name, parent); ap = new("ap", this); endfunction
  task run_phase(uvm_phase phase);
    phase.raise_objection(this);
    for (int i = 0; i < 3; i++) begin item t = item::type_id::create("t"); t.op = i; t.addr = i * 100; ap.write(t); #1; end
    phase.drop_objection(this);
  endtask
endclass
class test extends uvm_test;
  `uvm_component_utils(test)
  producer p; coverage c;
  function new(string name, uvm_component parent); super.new(name, parent); endfunction
  function void build_phase(uvm_phase phase); p = producer::type_id::create("p", this); c = coverage::type_id::create("c", this); endfunction
  function void connect_phase(uvm_phase phase); p.ap.connect(c.analysis_export); endfunction
  function void report_phase(uvm_phase phase);
    uvm_report_server server = uvm_report_server::get_server();
    if (server.get_severity_count(UVM_ERROR) == 0 && server.get_severity_count(UVM_FATAL) == 0) $display("UVM TEST PASSED");
  endfunction
endclass
endpackage
module t; import uvm_pkg::*; import coverage_pkg::*; initial run_test("test"); endmodule
