// VSIM-M10-QUAL-171. Exercise the guarded and disabled arms with an
// address too wide for int. A failed solve must preserve all three fields.
class Bus;
  localparam int W = 37;
  typedef logic [W-1:0] word_t;
  typedef enum { LOAD, STORE, IDLE } op_t;
  rand word_t addr;
  rand op_t op;
  rand bit [3:0] amount;
  constraint aligned { op inside {LOAD, STORE} -> addr % (1 << amount) == 0; }
endclass
module t;
  Bus b;
  int i, high, ok;
  initial begin
    b = new;
    high = 0;
    b.amount.rand_mode(0);
    for (i=0; i<16; i++) begin
      b.amount = i;
      ok = b.randomize() with { op == Bus::STORE; };
      if (!ok || b.op != 1 || b.amount != i) $stop;
      if ((b.addr & ((37'd1 << i)-1)) != 0) $stop;
      if ((b.addr >> 32) != 0) high++;
    end
    if (high == 0) $stop;
    b.addr.rand_mode(0);
    b.amount.rand_mode(1);
    b.addr = 3;
    ok = b.randomize() with { op == Bus::IDLE; amount == 5; };
    if (!ok || b.op != 2 || b.amount != 5 || b.addr != 3) $stop;
    ok = b.randomize() with { op == Bus::LOAD; amount == 2; };
    if (ok || b.op != 2 || b.amount != 5 || b.addr != 3) $stop;
    ok = b.randomize() with { op == Bus::LOAD; };
    if (!ok || b.op != 0 || b.amount != 0 || b.addr != 3) $stop;
    $display("ALIGN_OK");
    $finish;
  end
endmodule
