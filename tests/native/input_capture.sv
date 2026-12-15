// Check input capture, contradictory declarations and failure atomicity.
class Packet;
  rand bit [7:0] addr, data;
  constraint valid_addr { addr < 40; }
  constraint valid_data { data >= 10 && data <= 90; }
  function int attempt(bit [7:0] a, bit [7:0] d);
    return randomize() with { addr==a; data==d; };
  endfunction
endclass
class Empty;
  rand int n;
  constraint lower { n>7; }
  constraint upper { n<8; }
endclass
module t;
  Packet p;
  Empty e;
  int ok;
  initial begin
    p=new;
    e=new;
    ok=p.attempt(39,90);
    if (!ok || p.addr!=39 || p.data!=90) $stop;
    ok=p.attempt(40,40);
    if (ok || p.addr!=39 || p.data!=90) $stop;
    ok=p.attempt(3,9);
    if (ok || p.addr!=39 || p.data!=90) $stop;
    e.n=12;
    ok=e.randomize();
    if (ok || e.n!=12) $stop;
    $display("capture checked");
    $finish;
  end
endmodule
