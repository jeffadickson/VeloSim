package p;
  class b; int unsigned z; string nm; function new(string n="b"); nm=n; endfunction endclass
  class s extends b; rand int unsigned count; string l="q"; constraint c_count { soft count == 4; } function new(string n="s"); super.new(n); endfunction endclass
  class s2 extends b; rand int unsigned count; rand bit [7:0] o; constraint c_count { soft count == 4; } constraint c_o { o < 9; } endclass
  class rb; rand bit [3:0] k; constraint c_k { k < 5; } endclass
  class s3 extends rb; rand int unsigned count; constraint c_count { soft count inside {[4:6]}; } endclass
  class s4 extends s; endclass
  class t0 extends b; rand int v; constraint a { soft v == 1; } constraint a2 { soft v == 2; } endclass
  class t1 extends t0; constraint d1 { soft v == 3; } constraint d2 { soft v inside {[4:5]}; } endclass
  class t2 extends t1; constraint h { v != 4; } endclass
endpackage
module t; import p::*; initial begin s a; s2 c; s3 d; s4 e; t0 f; t1 g; t2 h; a=new; c=new; d=new; e=new; f=new; g=new; h=new;
 for (int i=0;i<20;i++) begin
 if(!a.randomize() || a.count!=4) begin $display("BAD1 %0d",a.count); $finish; end
 if(!a.randomize() with {count==6;} || a.count!=6) begin $display("BAD2 %0d",a.count); $finish; end
 if(!c.randomize() || c.count!=4 || c.o>8) begin $display("BAD3 %0d",c.count); $finish; end
 if(!c.randomize() with {count==7;} || c.count!=7 || c.o>8) begin $display("BAD4 %0d",c.count); $finish; end
 if(!d.randomize() || !(d.count inside {[4:6]}) || d.k>4) begin $display("BAD5 %0d",d.count); $finish; end
 if(!d.randomize() with {count>5; count<9;} || d.count!=6 || d.k>4) begin $display("BAD6 %0d",d.count); $finish; end
 if(!e.randomize() || e.count!=4) begin $display("BAD7 %0d",e.count); $finish; end
 if(!f.randomize() || f.v!=2) begin $display("BAD8 %0d",f.v); $finish; end
 if(!g.randomize() || !(g.v inside {4,5})) begin $display("BAD9 %0d",g.v); $finish; end
 if(!h.randomize() || h.v!=5) begin $display("BAD10 %0d",h.v); $finish; end
 if(!g.randomize() with {v<4;} || g.v!=3) begin $display("BAD11 %0d",g.v); $finish; end
 if(!g.randomize() with {v<3;} || g.v!=2) begin $display("BAD12 %0d",g.v); $finish; end
 end
 $display("SOFTBASES_OK"); $finish; end endmodule
