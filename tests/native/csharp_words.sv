// Small exact support, signed powers, a forced byte and guarded pins.
class Mixed;
  rand int y;
  rand int z;
  rand int u;
  rand bit one;
  rand bit [31:0] value;
  rand int outval;
  constraint sign {
    y**2==4; y>-4; y<4;
    z**2==4; z>-4; z<0;
    u**2**3<1000; u>2; u<10;
  }
  constraint pins {
    one==1;
    value[15:8]==8'ha7;
    if (one) outval==42;
    else y!=y;
  }
endclass
class Impossible;
  rand int x;
  constraint narrow { x>-4; x<4; x**2==3; }
endclass
class Conflict;
  rand bit [31:0] bits;
  constraint power { bits**3 != 0; }
  constraint pin { bits[7:4]==4'ha; bits[5:2]==4'h0; }
endclass
module t;
  Mixed m;
  Conflict c;
  Impossible impossible;
  int base;
  int negative;
  int positive;
  initial begin
    m=new();
    m.srandom(386001);
    repeat (1024) begin
      if (!m.randomize()) $stop;
      if (m.y==2) positive++;
      else if (m.y==-2) negative++;
      else $stop;
      if (m.one!=1 || m.outval!=42 || m.z!=-2 || m.u!=3) $stop;
      if (m.value[15:8]!=8'ha7) $stop;
    end
    if (positive<420 || negative<420) $stop;
    base=3;
    if (base**4'shf!=0 || base**4'hf!=14348907) $stop;
    if (32'sd0+4'shf!=-1 || 32'sd0+4'hf!=15) $stop;
    impossible=new();
    impossible.x=23;
    if (impossible.randomize() || impossible.x!=23) $stop;
    m.y=1;
    m.y.rand_mode(0);
    if (m.randomize() || m.y!=1) $stop;
    c=new();
    c.bits=32'h12345678;
    if (c.randomize()) $stop;
    if (c.bits!=32'h12345678) $stop;
    $display("WORDS_OK");
    $finish;
  end
endmodule
