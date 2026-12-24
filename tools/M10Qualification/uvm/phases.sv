// Phasing: run-time phases, a phase of the user's own, two domains, drain time, a jump back to reset, late objections.
// The two libraries treat the second domain differently: a jump in one domain restarts it in UVM 2017 only.
`ifndef UVM_VERSION_POST_2017
`define JUMP_MOVES_ALL_DOMAINS
`endif
package phase_pkg;
  import uvm_pkg::*;
  `define CHECK(cond) if (!(cond)) `uvm_error("CHECK", $sformatf("failed on line %0d", `__LINE__))
  typedef class stage;

  class training_phase extends uvm_task_phase;
    static local training_phase m_inst;
    function new(string name = "training"); super.new(name); endfunction
    static function training_phase get(); if (m_inst == null) m_inst = new(); return m_inst; endfunction
    virtual task exec_task(uvm_component comp, uvm_phase phase); stage s; if ($cast(s, comp)) s.training_phase(phase); endtask
  endclass

  class stage extends uvm_component;
    `uvm_component_utils(stage)
    string trace[$]; int step = 10; int resets; bit started_late;
    function new(string name, uvm_component parent); super.new(name, parent); endfunction
    function void note(uvm_phase phase); trace.push_back($sformatf("%s@%0t", phase.get_name(), $time)); endfunction
    task spend(uvm_phase phase, int n); phase.raise_objection(this); note(phase); #(n); phase.drop_objection(this); endtask
    virtual task reset_phase(uvm_phase phase); resets++; spend(phase, step); endtask
    virtual task configure_phase(uvm_phase phase); spend(phase, 2 * step); endtask
    virtual task training_phase(uvm_phase phase); spend(phase, step); endtask
    virtual task main_phase(uvm_phase phase); spend(phase, 3 * step); endtask
    virtual task post_shutdown_phase(uvm_phase phase); spend(phase, 1); endtask
    virtual function void phase_ready_to_end(uvm_phase phase);
      if (phase.is(uvm_shutdown_phase::get()) && !started_late) begin
        started_late = 1; phase.raise_objection(this, "late work");
        fork begin #7; phase.drop_objection(this, "late work"); end join_none
      end
    endfunction
    virtual function void phase_started(uvm_phase phase); if (phase.get_name() == "extract") note(phase); endfunction
  endclass

  class phase_test extends uvm_test;
    `uvm_component_utils(phase_test)
    stage slow, fast; uvm_domain other; string mine[$]; int jumps, ended; time run_end;
    function new(string name, uvm_component parent); super.new(name, parent); endfunction
    virtual function void build_phase(uvm_phase phase);
      uvm_phase schedule;
      super.build_phase(phase);
      slow = stage::type_id::create("slow", this); fast = stage::type_id::create("fast", this); fast.step = 4;
      schedule = uvm_domain::get_uvm_domain(); schedule.add(training_phase::get(), .after_phase(schedule.find_by_name("configure")), .before_phase(schedule.find_by_name("post_configure")));
      other = new("other"); uvm_domain::add_uvm_phases(other); uvm_domain::get_common_domain().add(other, .with_phase(uvm_domain::get_common_domain().find(uvm_run_phase::get())));
      fast.set_domain(other);
    endfunction
    virtual function void end_of_elaboration_phase(uvm_phase phase); uvm_root::get().set_timeout(1ms); endfunction
    virtual task run_phase(uvm_phase phase);
      phase.get_objection().set_drain_time(this, 25); phase.raise_objection(this); #5; phase.drop_objection(this);
    endtask
    virtual task main_phase(uvm_phase phase);
      if (jumps == 0) begin phase.raise_objection(this); #12; jumps++; phase.jump(uvm_reset_phase::get()); #1000; `uvm_error("JUMP", "the phase went on") end
    endtask
    virtual task pre_reset_phase(uvm_phase phase); mine.push_back("pre_reset"); endtask
    virtual task shutdown_phase(uvm_phase phase); fork forever #3; join_none mine.push_back("shutdown"); endtask
    virtual function void phase_ended(uvm_phase phase); if (phase.get_name() == "main") ended++; if (phase.get_name() == "run") run_end = $time; endfunction
    virtual function void report_phase(uvm_phase phase);
      string s, f;
      foreach (slow.trace[i]) s = {s, slow.trace[i], " "}; foreach (fast.trace[i]) f = {f, fast.trace[i], " "};
      `uvm_info("SLOW", s, UVM_LOW) `uvm_info("FAST", f, UVM_LOW) `uvm_info("MINE", $sformatf("%p ended %0d run %0t", mine, ended, run_end), UVM_LOW)
      `CHECK(s == "reset@0 configure@10 training@30 main@40 reset@52 configure@62 training@82 main@92 post_shutdown@129 extract@130 ")
`ifdef JUMP_MOVES_ALL_DOMAINS
      `CHECK(slow.resets == 2 && fast.resets == 2)
      `CHECK(f == "reset@0 configure@4 main@12 post_shutdown@31 reset@32 configure@36 main@44 post_shutdown@56 extract@130 ")
`else
      `CHECK(slow.resets == 2 && fast.resets == 1)
      `CHECK(f == "reset@0 configure@4 main@12 post_shutdown@31 extract@130 ")
`endif
      `CHECK(run_end == 130)
      if (uvm_report_server::get_server().get_severity_count(UVM_ERROR) == 0) $display("** UVM TEST PASSED **");
    endfunction
  endclass
endpackage
module top;
  import uvm_pkg::*; import phase_pkg::*;
  initial run_test("phase_test");
endmodule
