// Interface handles as constructor inputs, class members and parameters.
interface class Reader;
  typedef int int_t;
  pure virtual function int read(int_t val);
endclass
interface class WideReader extends Reader;
  pure virtual function int read_pair(int_t v1, int_t v2);
endclass
class Plain implements Reader;
  function int read(Reader::int_t val); return val + 1; endfunction
endclass

interface Dv; int id; endinterface
package tb;
  class Monitor #(parameter int unsigned Count);
    int captured;
    virtual Dv kept;
    function new(virtual Dv handles[Count-1:0]);
      captured = Count;
      kept = handles[3];
    endfunction
  endclass
endpackage

interface Bus #(parameter int W = 1, X = 2); logic [W-1:0] data; endinterface
interface BusTyped #(parameter type T); T data; endinterface
typedef struct packed { logic x; } flag_t;

interface PBus;
  logic req, grant;
  logic [7:0] addr, data;
  modport phy(input addr, ref data);
endinterface
class Holder #(type T = logic);
  T x[0:3];
endclass

// Never instantiated: only its shape is needed.
interface Unused (input logic k);
  logic data;
  logic [7:0] arr[0:1];
endinterface
class UsesUnused;
  virtual Unused vif;
  function void write(virtual Unused other); other.data = 1; endfunction
endclass

module t;
  Plain plain;
  Reader reader;
  Dv dv[5:0] ();
  Bus #(6, 3) bus1 ();
  virtual Bus #(6, 3) vbus1 = bus1;
  Bus bus2 ();
  virtual Bus #(.W(1), .X(2)) vbus2 = bus2;
  BusTyped #(flag_t) bus3 ();
  virtual BusTyped #(flag_t) vbus3 = bus3;
  PBus ia (), ib ();
  virtual PBus va, vb;
  Holder #(virtual PBus) holder;
  UsesUnused unused;
  initial begin
    static tb::Monitor #(.Count(6)) m = new(dv);
    plain = new;
    reader = plain;
    if (plain.read(2) != 3 || reader.read(4) != 5) $stop;

    if (m.captured != 6) $stop;
    m.kept.id = 33;
    if (dv[3].id != 33 || dv[2].id != 0) $stop;

    bus1.data = '1;
    if (vbus1.data != 6'b111111 || vbus1.X != 3) $stop;
    bus2.data = '1;
    if (vbus2.data != 1'b1 || vbus2.X != 2) $stop;
    bus3.data.x = '1;
    if (vbus3.data.x != 1'b1) $stop;

    va = ia;
    vb = ib;
    if (va != ia || va == vb) $stop;
    holder = new;
    holder.x[0] = va;
    holder.x[1] = vb;
    holder.x[0].addr = 8'haa;
    holder.x[1].addr = 8'hbb;
    if (ia.addr != 8'haa || ib.addr != 8'hbb || holder.x[0].addr !== 8'haa) $stop;
    if (unused != null) $stop;
    $display("IFACEHANDLES_OK");
    $finish;
  end
endmodule
