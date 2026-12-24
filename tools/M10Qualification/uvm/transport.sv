// Transaction-level ports: FIFOs, request and response channels, transport, blocking and non-blocking sockets, comparators.
package tlm_pkg;
  import uvm_pkg::*;
  `define CHECK(cond) if (!(cond)) `uvm_error("CHECK", $sformatf("failed on line %0d", `__LINE__))

  class word extends uvm_transaction;
    int value;
    `uvm_object_utils_begin(word)
      `uvm_field_int(value, UVM_DEFAULT)
    `uvm_object_utils_end
    function new(string name = "word"); super.new(name); endfunction
    virtual function string convert2string(); return $sformatf("%0d", value); endfunction
    static function word make(int v); word w = new("w"); w.value = v; return w; endfunction
  endclass

  class producer extends uvm_component;
    `uvm_component_utils(producer)
    uvm_blocking_put_port #(word) out; uvm_analysis_port #(word) copy;
    function new(string name, uvm_component parent); super.new(name, parent); out = new("out", this); copy = new("copy", this); endfunction
    virtual task run_phase(uvm_phase phase);
      phase.raise_objection(this);
      for (int i = 0; i < 10; i++) begin word w = word::make(i); copy.write(w); out.put(w); #1; end
      phase.drop_objection(this);
    endtask
  endclass

  class consumer extends uvm_component;
    `uvm_component_utils(consumer)
    uvm_get_peek_port #(word) in; uvm_analysis_port #(word) out; int sum;
    function new(string name, uvm_component parent); super.new(name, parent); in = new("in", this); out = new("out", this); endfunction
    virtual task run_phase(uvm_phase phase);
      word a, b;
      forever begin
        in.peek(a); `CHECK(in.can_get()) in.get(b); `CHECK(a == b) sum += b.value; out.write(b); #3;
        if (in.try_get(b)) begin sum += b.value; out.write(b); end
      end
    endtask
  endclass

  class squarer extends uvm_component;
    `uvm_component_utils(squarer)
    uvm_blocking_transport_imp #(word, word, squarer) imp;
    function new(string name, uvm_component parent); super.new(name, parent); imp = new("imp", this); endfunction
    task transport(word req, output word rsp); #2; rsp = word::make(req.value * req.value); endtask
  endclass

  class initiator extends uvm_component;
    `uvm_component_utils(initiator)
    uvm_tlm_b_initiator_socket #(uvm_tlm_generic_payload) b; uvm_tlm_nb_initiator_socket #(initiator) nb; int responses;
    function new(string name, uvm_component parent); super.new(name, parent); b = new("b", this); nb = new("nb", this, this); endfunction
    function uvm_tlm_sync_e nb_transport_bw(uvm_tlm_generic_payload t, ref uvm_tlm_phase_e p, input uvm_tlm_time delay);
      `CHECK(p == BEGIN_RESP) responses++; p = END_RESP; return UVM_TLM_COMPLETED;
    endfunction
    virtual task run_phase(uvm_phase phase);
      uvm_tlm_generic_payload t; uvm_tlm_time delay; byte unsigned data[]; uvm_tlm_phase_e p; uvm_tlm_sync_e s;
      phase.raise_objection(this);
      delay = new("delay", 1.0e-9);
      for (int i = 0; i < 4; i++) begin
        t = new("t"); data = new[4]; foreach (data[k]) data[k] = 16 * i + k;
        t.set_command(UVM_TLM_WRITE_COMMAND); t.set_address(64'h100 + 4 * i); t.set_data(data); t.set_data_length(4); t.set_streaming_width(4);
        b.b_transport(t, delay); `CHECK(t.is_response_ok())
      end
      t = new("t"); data = new[4]; t.set_command(UVM_TLM_READ_COMMAND); t.set_address(64'h108); t.set_data(data); t.set_data_length(4); t.set_streaming_width(4);
      b.b_transport(t, delay); t.get_data(data); `CHECK(data[0] == 32 && data[3] == 35)
      t = new("far"); t.set_command(UVM_TLM_READ_COMMAND); t.set_address(64'h9999); t.set_data(data); t.set_data_length(4);
      b.b_transport(t, delay); `CHECK(t.get_response_status() == UVM_TLM_ADDRESS_ERROR_RESPONSE)
      repeat (3) begin t = new("nb"); p = BEGIN_REQ; s = nb.nb_transport_fw(t, p, delay); `CHECK(s == UVM_TLM_UPDATED && p == END_REQ) #20; end
      `CHECK(responses == 3)
      phase.drop_objection(this);
    endtask
  endclass

  class target extends uvm_component;
    `uvm_component_utils(target)
    uvm_tlm_b_target_socket #(target) b; uvm_tlm_nb_target_socket #(target) nb; byte unsigned store[bit [63:0]];
    function new(string name, uvm_component parent); super.new(name, parent); b = new("b", this, this); nb = new("nb", this, this); endfunction
    task b_transport(uvm_tlm_generic_payload t, uvm_tlm_time delay);
      byte unsigned data[]; #5;
      if (t.get_address() >= 'h1000) begin t.set_response_status(UVM_TLM_ADDRESS_ERROR_RESPONSE); return; end
      t.get_data(data);
      if (t.is_write()) foreach (data[i]) store[t.get_address() + i] = data[i];
      else begin foreach (data[i]) data[i] = store[t.get_address() + i]; t.set_data(data); end
      t.set_response_status(UVM_TLM_OK_RESPONSE);
    endtask
    function uvm_tlm_sync_e nb_transport_fw(uvm_tlm_generic_payload t, ref uvm_tlm_phase_e p, input uvm_tlm_time delay);
      `CHECK(p == BEGIN_REQ) p = END_REQ;
      fork begin automatic uvm_tlm_phase_e q = BEGIN_RESP; uvm_tlm_sync_e s; #10; s = nb.nb_transport_bw(t, q, delay); `CHECK(s == UVM_TLM_COMPLETED && q == END_RESP) end join_none
      return UVM_TLM_UPDATED;
    endfunction
  endclass


  `uvm_analysis_imp_decl(_early)
  `uvm_analysis_imp_decl(_late)
  class two_inputs extends uvm_scoreboard;
    `uvm_component_utils(two_inputs)
    uvm_analysis_imp_early #(word, two_inputs) early; uvm_analysis_imp_late #(word, two_inputs) late; word pending[$]; int matched;
    function new(string name, uvm_component parent); super.new(name, parent); early = new("early", this); late = new("late", this); endfunction
    function void write_early(word w); pending.push_back(w); endfunction
    function void write_late(word w); word e = pending.pop_front(); `CHECK(e != null && e.compare(w)) matched++; endfunction
  endclass

  class counter extends uvm_subscriber #(word);
    `uvm_component_utils(counter)
    int n; int last;
    function new(string name, uvm_component parent); super.new(name, parent); endfunction
    virtual function void write(word t); n++; last = t.value; endfunction
  endclass

  class tlm_test extends uvm_test;
    `uvm_component_utils(tlm_test)
    producer p; consumer c; uvm_tlm_fifo #(word) fifo; squarer sq; uvm_blocking_transport_port #(word, word) ask; initiator ini; target tgt;
    uvm_in_order_class_comparator #(word) cmp; two_inputs sb; counter cnt; uvm_tlm_req_rsp_channel #(word, word) chan; uvm_tlm_transport_channel #(word, word) tchan;
    function new(string name, uvm_component parent); super.new(name, parent); endfunction
    virtual function void build_phase(uvm_phase phase);
      super.build_phase(phase);
      p = producer::type_id::create("p", this); c = consumer::type_id::create("c", this); fifo = new("fifo", this, 3); sq = squarer::type_id::create("sq", this);
      ask = new("ask", this); ini = initiator::type_id::create("ini", this); tgt = target::type_id::create("tgt", this); cmp = new("cmp", this);
      sb = two_inputs::type_id::create("sb", this); cnt = counter::type_id::create("cnt", this); chan = new("chan", this, 2, 2); tchan = new("tchan", this);
    endfunction
    virtual function void connect_phase(uvm_phase phase);
      p.out.connect(fifo.blocking_put_export); c.in.connect(fifo.get_peek_export); ask.connect(sq.imp); ini.b.connect(tgt.b); ini.nb.connect(tgt.nb);
      p.copy.connect(cmp.before_export); c.out.connect(cmp.after_export); p.copy.connect(sb.early); c.out.connect(sb.late); c.out.connect(cnt.analysis_export);
    endfunction
    virtual task run_phase(uvm_phase phase);
      word r; bit done;
      phase.raise_objection(this);
      ask.transport(word::make(12), r); `CHECK(r.value == 144)
      fork
        begin word q; repeat (3) begin chan.get_request_export.get(q); chan.put_response_export.put(word::make(q.value + 1)); end end
        begin for (int i = 0; i < 3; i++) begin chan.put_request_export.put(word::make(10 * i)); chan.get_response_export.get(r); `CHECK(r.value == 10 * i + 1) end end
        begin word q; tchan.get_request_export.get(q); #4; tchan.put_response_export.put(word::make(-q.value)); end
        begin tchan.transport_export.transport(word::make(8), r); done = 1; `CHECK(r.value == -8) end
      join
      `CHECK(done)
      #60; phase.drop_objection(this);
    endtask
    virtual function void report_phase(uvm_phase phase);
      `CHECK(c.sum == 45) `CHECK(sb.matched == 10 && sb.pending.size() == 0) `CHECK(cnt.n == 10) `CHECK(fifo.is_empty() && fifo.size() == 3)
      `CHECK(cmp.m_matches == 10 && cmp.m_mismatches == 0)
      `CHECK(cnt.last == 9)
      if (uvm_report_server::get_server().get_severity_count(UVM_ERROR) == 0) $display("** UVM TEST PASSED **");
    endfunction
  endclass
endpackage
module top;
  import uvm_pkg::*; import tlm_pkg::*;
  initial run_test("tlm_test");
endmodule
