// Sequences with their own clock in assertions, and waits for sequences in procedural code (IEEE 1800-2023 9.4.2.4, 16.13).
package done; int count; endpackage

// The clock written in a sequence or property holds, and flows to what follows
module t_clocks; bit clk, c2; always #5 clk=~clk; always #7 c2=~c2; bit a,b,d; int n[12];
 sequence s; @(posedge clk) a ##1 b; endsequence
 sequence u(x,y); x ##1 y; endsequence
 sequence cs(ck,x,y); @(posedge ck) x ##1 y; endsequence
 property p; @(posedge clk) a |=> b; endproperty
 cover property (s) n[0]++;
 cover sequence (s) n[1]++;
 cover property (@(posedge clk) s) n[2]++;
 cover property (s |-> !a) n[3]++;
 cover property (s |=> 1) n[4]++;
 cover property (@(posedge c2) s) n[5]++;
 cover property (cs(clk,a,b)) n[6]++;
 cover property (p) n[7]++;
 cover property (cs(clk,a,b) ##1 !b) n[8]++;
 cover property (@(posedge clk) a ##1 b) n[9]++;
 assert property (s |-> a) else n[10]++;
 assert property (@(posedge clk) not s) else n[11]++;
 initial begin @(negedge clk) a=1; @(negedge clk) a=0; b=1; @(negedge clk) b=0; #60 foreach (n[i]) if (n[i] != 1) $display("%%Error %0d %0d", i, n[i]); done::count++; end
endmodule

// @s and s.triggered
module t_wait; bit clk; always #5 clk=~clk; bit a,b; int n; int hits;
 sequence s; @(posedge clk) a ##1 b; endsequence
 initial begin @s; hits++; if ($time!=25) $display("%%Error time %0t",$time); wait(s.triggered); done::count++; end
 initial begin @(negedge clk) a=1; @(negedge clk) a=0; b=1; @(negedge clk) b=0; end
endmodule

// Arguments, packages, default clocking, lists of events, two instances
package pk; sequence ps(ck, x); @(posedge ck) x ##1 !x; endsequence endpackage
module m_forms #(parameter int at = 0)(input bit clk, input bit a, b); import pk::*; int n, k, q;
 sequence s; @(posedge clk) a ##1 b; endsequence
 sequence z(x); a ##[1:2] x; endsequence
 default clocking cb @(posedge clk); endclocking
 always @s n++;
 always @(z(b) or negedge clk) if (z(b).triggered) k++;
 initial forever begin @(ps(clk,a)); q++; end
 initial begin wait (s.triggered); if ($time != at || !s.triggered) $display("%%Error at %0t", $time); #1 if (s.triggered) $display("%%Error still triggered"); end
endmodule
module t_forms; bit clk; always #5 clk=~clk; bit a,b; m_forms #(25) u(clk,a,b); m_forms #(45) v(clk,b,a);
 initial begin @(negedge clk) a=1; @(negedge clk) a=0; b=1; @(negedge clk); @(negedge clk) b=0; a=1; @(negedge clk); #60 if (u.n != 1 || u.k != 2 || u.q != 1 || v.n != 1 || v.k != 2 || v.q != 1) $display("%%Error %0d %0d %0d  %0d %0d %0d",u.n,u.k,u.q,v.n,v.k,v.q); done::count++; end
endmodule

module t;
  t_clocks t_clocks_i();
  t_wait t_wait_i();
  t_forms t_forms_i();
  initial #1000 begin
    if (done::count == 3) $display("SEQUENCEEVENTS_OK");
    else $display("%0d of 3 finished", done::count);
    $finish;
  end
endmodule
