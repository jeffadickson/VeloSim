// Selects of array elements and members reached through instances,
// interface handles and class handles.
module memory;
  logic [71:0] mem[71:0];
  initial mem[0] = 72'h12_3456789a_bcdef0a5;
endmodule
module wrapper;
  typedef struct packed { logic [3:0] tag; } meta_t;
  typedef struct packed { meta_t meta; } pkt_t;
  pkt_t out_pkt[1:0];
  initial out_pkt[0].meta.tag = 4'h9;
endmodule
interface Iface (input logic clk);
  logic inp, io;
  clocking cb @(posedge clk); input inp; inout io; endclocking
endinterface
class Baz; logic [3:0] m_sus = 4'b1100; endclass
class Foo;
  Baz m_val = new;
  task update(input logic [1:0] v); m_val.m_sus[1:0] = v; endtask
endclass
class Splitter;
  typedef string parts_t[];
  static function parts_t split();
    string q[$];
    q.push_back("a");
    q.push_back("b");
    return q;
  endfunction
endclass
module t;
  bit clk;
  logic o1, o2;
  Foo f;
  string parts[];
  typedef bit bit_q_t[$];
  byte packed_q[$];
  bit bits[$];
  logic [15:0] joined;
  memory i_memory ();
  wrapper u_wrapper ();
  Iface mod0 (clk);
  virtual Iface mod1 = mod0;
  wire [71:0] ctrl;
  wire [7:0] low;
  wire [3:0] tag;
  assign ctrl = i_memory.mem[0];
  assign low = i_memory.mem[0][7:0];
  assign tag = u_wrapper.out_pkt[0].meta.tag;
  always #5 clk = ~clk;
  initial begin
    #1 if (ctrl != 72'h12_3456789a_bcdef0a5 || low != 8'ha5 || tag != 9) $stop;

    f = new;
    f.update(2'b10);
    if (f.m_val.m_sus != 4'b1110) $stop;

    // A queue result converts to the declared dynamic array type.
    parts = Splitter::split();
    if (parts.size() != 2 || parts[0] != "a" || parts[1] != "b") $stop;

    packed_q.push_back(8'h12);
    packed_q.push_back(8'h35);
    bits = {<<8{bit_q_t'({<<{packed_q}})}};
    if (bits.size() != 16) $stop;
    foreach (bits[i]) joined[15-i] = bits[i];
    if (joined != 16'b0100100010101100) $stop;

    // Clocking inputs hold the value from before the edge.
    mod0.inp = 1;
    mod0.io = 0;
    @(t.mod0.cb) o1 = t.mod1.cb.inp;
    mod0.io = 1;
    if (o1 !== 1) $stop;
    @(t.mod1.cb) o2 = t.mod1.cb.io;
    if (o2 !== 1) $stop;
    $display("HIERMEMBERS_OK");
    $finish;
  end
endmodule
