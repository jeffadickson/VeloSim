// VSIM-M10-QUAL-224. Weights use legal values and live state.
class Bundle;
  rand int x,y,z;
  int source[4:2]='{5,7,11};
  int choices[$]='{17,23};
  constraint c {
    x dist { [1:3] := 0, 7, 11 := 3 };
    y dist { source };
    z dist { choices };
  }
endclass
class Trim;
  rand bit [3:0] x;
  constraint c { x dist { [4'd2:4'd8] := 1 }; }
  constraint d { x > 4'd5; }
endclass
module t;
  Bundle b;
  Trim m;
  int hits;
  int lo;
  int hi;
  int old;
  initial begin
    b=new;
    m=new;
    b.srandom(333001);
    m.srandom(333002);
    if (b.source[4]!=5 || b.source[3]!=7 || b.source[2]!=11) $stop;
    b.source[4]=31;
    b.choices[0]=37;
    repeat (4096) begin
      if (!b.randomize() || !m.randomize()) $stop;
      if (!(b.x inside {7,11}) || !(b.y inside {31,7,11}) || !(b.z inside {37,23})) $stop;
      if (b.x==11) hits++;
      if (m.x<6 || m.x>8) $stop;
      if (m.x==6) lo++;
      if (m.x==8) hi++;
    end
    if (hits<2850 || hits>3250 || lo<1200 || lo>1550 || hi<1200 || hi>1550) $stop;
    b.z.rand_mode(0);
    b.z=99;
    old=b.x;
    if (b.randomize() || b.z!=99 || b.x!=old) $stop;
    $display("TABLES_OK");
    $finish;
  end
endmodule
