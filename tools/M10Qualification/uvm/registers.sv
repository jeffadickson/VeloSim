// A register model on a small bus: adapter, predictor, front door, back door, memory and the library's own sequences.
interface apb_if(input logic clk);
  logic rst_n, sel, enable, write, ready;
  logic [7:0] addr;
  logic [31:0] wdata, rdata;
endinterface

module regs_dut(apb_if bus);
  logic [31:0] ctrl, irq, scratch[4], mem[16];
  logic [15:0] hits;
  always_ff @(posedge bus.clk or negedge bus.rst_n)
    if (!bus.rst_n) begin
      ctrl <= 32'h0000_00a5; irq <= 32'h0000_000f; hits <= 0; bus.ready <= 0; bus.rdata <= 0;
      foreach (scratch[i]) scratch[i] <= 32'h100 * i;
    end else begin
      bus.ready <= bus.sel && bus.enable && !bus.ready;
      if (bus.sel && bus.enable && !bus.ready) begin
        hits <= hits + 1;
        if (bus.write) begin
          casez (bus.addr)
            8'h00: ctrl <= {16'h0, bus.wdata[15:0]};
            8'h08: irq <= irq & ~bus.wdata;
            8'b0001_????: scratch[bus.addr[3:2]] <= bus.wdata;
            8'b01??_????: mem[bus.addr[5:2]] <= bus.wdata;
            default: ;
          endcase
        end else begin
          casez (bus.addr)
            8'h00: bus.rdata <= ctrl;
            8'h04: bus.rdata <= 32'hcafe_0001;
            8'h08: bus.rdata <= irq;
            8'b0001_????: bus.rdata <= scratch[bus.addr[3:2]];
            8'b01??_????: bus.rdata <= mem[bus.addr[5:2]];
            default: bus.rdata <= 0;
          endcase
        end
      end
    end
endmodule

package regs_pkg;
  import uvm_pkg::*;

  class apb_item extends uvm_sequence_item;
    rand bit write; rand bit [7:0] addr; rand bit [31:0] data;
    `uvm_object_utils_begin(apb_item)
      `uvm_field_int(write, UVM_ALL_ON)
      `uvm_field_int(addr, UVM_ALL_ON)
      `uvm_field_int(data, UVM_ALL_ON)
    `uvm_object_utils_end
    function new(string name = "apb_item"); super.new(name); endfunction
  endclass

  class apb_adapter extends uvm_reg_adapter;
    `uvm_object_utils(apb_adapter)
    function new(string name = "apb_adapter"); super.new(name); supports_byte_enable = 0; provides_responses = 0; endfunction
    virtual function uvm_sequence_item reg2bus(const ref uvm_reg_bus_op rw);
      apb_item t = apb_item::type_id::create("t");
      t.write = rw.kind == UVM_WRITE; t.addr = rw.addr; t.data = rw.data;
      return t;
    endfunction
    virtual function void bus2reg(uvm_sequence_item bus_item, ref uvm_reg_bus_op rw);
      apb_item t;
      if (!$cast(t, bus_item)) `uvm_fatal("ADAPT", "not a bus item")
      rw.kind = t.write ? UVM_WRITE : UVM_READ; rw.addr = t.addr; rw.data = t.data; rw.status = UVM_IS_OK;
    endfunction
  endclass

  class apb_driver extends uvm_driver #(apb_item);
    `uvm_component_utils(apb_driver)
    virtual apb_if vif;
    function new(string name, uvm_component parent); super.new(name, parent); endfunction
    virtual task run_phase(uvm_phase phase);
      vif.sel <= 0; vif.enable <= 0;
      forever begin
        seq_item_port.get_next_item(req);
        @(negedge vif.clk); vif.sel <= 1; vif.enable <= 0; vif.write <= req.write; vif.addr <= req.addr; vif.wdata <= req.data;
        @(negedge vif.clk); vif.enable <= 1;
        do @(negedge vif.clk); while (!vif.ready);
        if (!req.write) req.data = vif.rdata;
        vif.sel <= 0; vif.enable <= 0;
        seq_item_port.item_done();
      end
    endtask
  endclass

  class apb_monitor extends uvm_monitor;
    `uvm_component_utils(apb_monitor)
    virtual apb_if vif; uvm_analysis_port #(apb_item) ap; int seen;
    function new(string name, uvm_component parent); super.new(name, parent); ap = new("ap", this); endfunction
    virtual task run_phase(uvm_phase phase);
      forever begin
        @(posedge vif.clk);
        #1;
        if (vif.rst_n && vif.sel && vif.enable && vif.ready) begin
          apb_item t = apb_item::type_id::create("t");
          t.write = vif.write; t.addr = vif.addr; t.data = vif.write ? vif.wdata : vif.rdata;
          seen++; ap.write(t);
        end
      end
    endtask
  endclass

  class ctrl_reg extends uvm_reg;
    `uvm_object_utils(ctrl_reg)
    rand uvm_reg_field enable, mode, limit;
    function new(string name = "ctrl_reg"); super.new(name, 32, UVM_NO_COVERAGE); endfunction
    virtual function void build();
      enable = uvm_reg_field::type_id::create("enable"); mode = uvm_reg_field::type_id::create("mode"); limit = uvm_reg_field::type_id::create("limit");
      enable.configure(this, 1, 0, "RW", 0, 1'h1, 1, 1, 0);
      mode.configure(this, 7, 1, "RW", 0, 7'h52, 1, 1, 0);
      limit.configure(this, 8, 8, "RW", 0, 8'h0, 1, 1, 1);
    endfunction
  endclass

  class id_reg extends uvm_reg;
    `uvm_object_utils(id_reg)
    uvm_reg_field id;
    function new(string name = "id_reg"); super.new(name, 32, UVM_NO_COVERAGE); endfunction
    virtual function void build();
      id = uvm_reg_field::type_id::create("id"); id.configure(this, 32, 0, "RO", 0, 32'hcafe_0001, 1, 0, 1);
    endfunction
  endclass

  class irq_reg extends uvm_reg;
    `uvm_object_utils(irq_reg)
    rand uvm_reg_field pending;
    function new(string name = "irq_reg"); super.new(name, 32, UVM_NO_COVERAGE); endfunction
    virtual function void build();
      pending = uvm_reg_field::type_id::create("pending"); pending.configure(this, 32, 0, "W1C", 0, 32'hf, 1, 1, 1);
    endfunction
  endclass

  class scratch_reg extends uvm_reg;
    `uvm_object_utils(scratch_reg)
    rand uvm_reg_field value; int index;
    function new(string name = "scratch_reg"); super.new(name, 32, UVM_NO_COVERAGE); endfunction
    virtual function void build();
      value = uvm_reg_field::type_id::create("value"); value.configure(this, 32, 0, "RW", 0, 32'h100 * index, 1, 1, 1);
    endfunction
  endclass

  // Reaches the storage of the design through the interface that the top module binds.
  virtual class storage;
    static storage it;
    pure virtual function bit [31:0] peek(int index);
    pure virtual function void poke(int index, bit [31:0] data);
  endclass

  class scratch_backdoor extends uvm_reg_backdoor;
    `uvm_object_utils(scratch_backdoor)
    int index;
    function new(string name = "scratch_backdoor"); super.new(name); endfunction
    virtual task write(uvm_reg_item rw);
      do_pre_write(rw); storage::it.poke(index, rw.value[0]); rw.status = UVM_IS_OK; do_post_write(rw);
    endtask
    virtual function void read_func(uvm_reg_item rw);
      rw.value[0] = storage::it.peek(index); rw.status = UVM_IS_OK;
    endfunction
  endclass

  class count_cb extends uvm_reg_cbs;
    `uvm_object_utils(count_cb)
    int writes, reads;
    function new(string name = "count_cb"); super.new(name); endfunction
    virtual task post_write(uvm_reg_item rw); writes++; endtask
    virtual task post_read(uvm_reg_item rw); reads++; endtask
  endclass

  class regs_block extends uvm_reg_block;
    `uvm_object_utils(regs_block)
    rand ctrl_reg ctrl; id_reg id; rand irq_reg irq; rand scratch_reg scratch[4]; uvm_mem mem;
    function new(string name = "regs_block"); super.new(name, UVM_NO_COVERAGE); endfunction
    virtual function void build();
      ctrl = ctrl_reg::type_id::create("ctrl"); ctrl.configure(this); ctrl.build();
      id = id_reg::type_id::create("id"); id.configure(this); id.build();
      irq = irq_reg::type_id::create("irq"); irq.configure(this); irq.build();
      default_map = create_map("map", 0, 4, UVM_LITTLE_ENDIAN);
      default_map.add_reg(ctrl, 'h0, "RW"); default_map.add_reg(id, 'h4, "RO"); default_map.add_reg(irq, 'h8, "RW");
      foreach (scratch[i]) begin
        scratch_backdoor door = new($sformatf("door%0d", i));
        scratch[i] = scratch_reg::type_id::create($sformatf("scratch%0d", i));
        scratch[i].index = i; scratch[i].configure(this); scratch[i].build();
        door.index = i; scratch[i].set_backdoor(door);
        default_map.add_reg(scratch[i], 'h10 + 4 * i, "RW");
      end
      mem = new("mem", 16, 32, "RW", UVM_NO_COVERAGE); mem.configure(this); default_map.add_mem(mem, 'h40, "RW");
      lock_model();
    endfunction
  endclass

  class regs_env extends uvm_env;
    `uvm_component_utils(regs_env)
    uvm_sequencer #(apb_item) sqr; apb_driver drv; apb_monitor mon;
    regs_block model; apb_adapter adapter; uvm_reg_predictor #(apb_item) predictor;
    function new(string name, uvm_component parent); super.new(name, parent); endfunction
    virtual function void build_phase(uvm_phase phase);
      super.build_phase(phase);
      sqr = new("sqr", this); drv = apb_driver::type_id::create("drv", this); mon = apb_monitor::type_id::create("mon", this);
      predictor = uvm_reg_predictor#(apb_item)::type_id::create("predictor", this);
      model = regs_block::type_id::create("model"); model.build(); model.reset(); adapter = apb_adapter::type_id::create("adapter");
      if (!uvm_config_db#(virtual apb_if)::get(this, "", "vif", drv.vif)) `uvm_fatal("NOVIF", "no interface")
      mon.vif = drv.vif;
    endfunction
    virtual function void connect_phase(uvm_phase phase);
      drv.seq_item_port.connect(sqr.seq_item_export);
      model.default_map.set_sequencer(sqr, adapter); model.default_map.set_auto_predict(0);
      predictor.map = model.default_map; predictor.adapter = adapter; mon.ap.connect(predictor.bus_in);
    endfunction
  endclass

  class regs_seq extends uvm_reg_sequence;
    `uvm_object_utils(regs_seq)
    regs_block m;
    function new(string name = "regs_seq"); super.new(name); endfunction
    `define EXPECT(got, want) if ((got) != (want)) `uvm_error("REG", $sformatf("line %0d: got %0h, expected %0h", `__LINE__, got, want))
    virtual task body();
      uvm_status_e status; uvm_reg_data_t data; uvm_reg regs[$];
      m.get_registers(regs); `EXPECT(regs.size(), 7)
      m.ctrl.write(status, 32'h0000_1234); `EXPECT(status, UVM_IS_OK)
      m.ctrl.read(status, data); `EXPECT(data, 32'h1234)
      #20;
      `EXPECT(m.ctrl.limit.get_mirrored_value(), 8'h12) `EXPECT(m.ctrl.mode.get(), 7'h1a) `EXPECT(m.ctrl.enable.get(), 0)
      m.ctrl.limit.set(8'h77); m.ctrl.enable.set(1); `EXPECT(m.ctrl.needs_update(), 1)
      m.ctrl.update(status); #20; `EXPECT(m.ctrl.needs_update(), 0)
      m.ctrl.mirror(status, UVM_CHECK); `EXPECT(m.ctrl.get(), 32'h7735)
      m.ctrl.limit.set(9); m.ctrl.update(status); m.ctrl.read(status, data); `EXPECT(data, 32'h0935)
      m.irq.write(status, 32'h5); m.irq.read(status, data); `EXPECT(data, 32'ha)
      #20; `EXPECT(m.irq.get_mirrored_value(), 32'ha)
      m.id.read(status, data); `EXPECT(data, 32'hcafe_0001)
      foreach (m.scratch[i]) begin
        m.scratch[i].write(status, 32'hbeef_0000 + i); m.scratch[i].peek(status, data); `EXPECT(data, 32'hbeef_0000 + i)
        m.scratch[i].poke(status, 32'h1111 * i); m.scratch[i].read(status, data); `EXPECT(data, 32'h1111 * i)
        m.scratch[i].write(status, 32'h55, UVM_BACKDOOR); m.scratch[i].mirror(status, UVM_CHECK);
      end
      for (int i = 0; i < 16; i++) m.mem.write(status, i, 32'h0101_0101 * i);
      for (int i = 0; i < 16; i++) begin m.mem.read(status, i, data); `EXPECT(data, 32'h0101_0101 * i) end
      repeat (8) begin
        if (!m.ctrl.randomize() with { limit.value == 9; enable.value == 1; mode.value inside {[3:5]}; }) `uvm_error("RAND", "ctrl")
        m.ctrl.update(status); m.ctrl.read(status, data);
        `EXPECT(data[15:8], 9) `EXPECT(data[0], 1) `EXPECT(data[7:1] inside {[3:5]}, 1)
      end
      if (m.ctrl.randomize() with { limit.value == 9; limit.value > 12; }) `uvm_error("RAND", "contradiction")
      if (!m.randomize() with { ctrl.limit.value > irq.pending.value; irq.pending.value > 3; scratch[2].value.value == 32'h77; }) `uvm_error("RAND", "block")
      `EXPECT(m.ctrl.limit.value > m.irq.pending.value && m.irq.pending.value > 3, 1) `EXPECT(m.scratch[2].value.value, 32'h77)
      `EXPECT(m.default_map.get_reg_by_offset('h18) == m.scratch[2], 1)
      `EXPECT(m.get_reg_by_name("irq") == m.irq, 1)
    endtask
  endclass

  class regs_test extends uvm_test;
    `uvm_component_utils(regs_test)
    regs_env env; count_cb cb; virtual apb_if vif;
    function new(string name, uvm_component parent); super.new(name, parent); endfunction
    virtual function void build_phase(uvm_phase phase);
      super.build_phase(phase); env = regs_env::type_id::create("env", this);
      if (!uvm_config_db#(virtual apb_if)::get(this, "", "vif", vif)) `uvm_fatal("NOVIF", "no interface")
    endfunction
    task pulse_reset(); vif.rst_n <= 0; #22; vif.rst_n <= 1; env.model.reset(); #10; endtask
    virtual task run_phase(uvm_phase phase);
      uvm_reg_hw_reset_seq reset_seq = new("reset_seq"); uvm_reg_bit_bash_seq bash = new("bash"); regs_seq mine = new("mine");
      uvm_mem_walk_seq walk = new("walk");
      phase.raise_objection(this);
      cb = new("cb"); uvm_reg_cb::add(env.model.scratch[1], cb);
      pulse_reset();
      reset_seq.model = env.model; reset_seq.start(null);
      mine.m = env.model; mine.start(null);
      uvm_resource_db#(bit)::set({"REG::", env.model.irq.get_full_name()}, "NO_REG_BIT_BASH_TEST", 1, this);
      pulse_reset();
      bash.model = env.model; bash.start(null);
      walk.model = env.model; walk.start(null);
      phase.drop_objection(this);
    endtask
    virtual function void report_phase(uvm_phase phase);
      `uvm_info("DONE", $sformatf("%0d bus transfers, callback saw %0d writes and %0d reads", env.mon.seen, cb.writes, cb.reads), UVM_LOW)
      if (env.mon.seen < 500 || cb.writes < 60 || cb.reads < 60) `uvm_error("FEW", "too few transfers")
      if (uvm_report_server::get_server().get_severity_count(UVM_ERROR) == 0) $display("** UVM TEST PASSED **");
    endfunction
  endclass
endpackage

module top;
  import uvm_pkg::*; import regs_pkg::*;
  logic clk = 0; always #5 clk = ~clk;
  apb_if bus(clk);
  regs_dut dut(bus);
  class dut_storage extends storage;
    virtual function bit [31:0] peek(int index); return dut.scratch[index]; endfunction
    virtual function void poke(int index, bit [31:0] data); dut.scratch[index] = data; endfunction
  endclass
  initial begin
    dut_storage s = new;
    storage::it = s;
    uvm_config_db#(virtual apb_if)::set(null, "*", "vif", bus);
    run_test("regs_test");
  end
endmodule
