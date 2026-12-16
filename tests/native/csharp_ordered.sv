// VSIM-M10-QUAL-174. With overlap and aggregate range weights,
// the first-variable mass for 1:2:3 is 1:1:2. Dependent model counts
// (1,2,3 keys respectively) must not multiply that distribution.
class Window;
  rand int count,key,delta;
  rand bit active;
  rand int cells[3];
  // An empty factor must leave the ordered distribution unchanged.
  constraint neutral {}
  constraint domain {
    key>=1 && key<=3;
    count>=key;
    count dist { [1:2] :/ 2, 3 := 1, 3 };
  }
  constraint flags { if (key>1) { active=='1; } else { active=='0; } }
  constraint permutation {
    foreach (cells[j]) { cells[j] inside {2,5,11}; }
    unique { cells[0], cells[1], cells[2] };
  }
  constraint priority_order { solve count before key; }
  constraint limit { soft delta; disable soft delta; delta<=count; }
endclass
module t;
  Window w;
  int a,b,c,ok;
  initial begin
    automatic bit active=0;
    w=new;
    w.srandom(275001);
    repeat (16384) begin
      ok=w.randomize();
      if (!ok || w.key<1 || w.key>w.count || w.delta>w.count) $stop;
      if (w.active!=(w.key>1)) $stop;
      if (w.cells[0]+w.cells[1]+w.cells[2]!=18) $stop;
      if (w.cells[0]==w.cells[1] || w.cells[1]==w.cells[2] || w.cells[2]==w.cells[0]) $stop;
      if (w.count==1) a++;
      else if (w.count==2) b++;
      else if (w.count==3) c++;
      else $stop;
    end
    if (a<3600 || a>4600 || b<3600 || b>4600 || c<7600 || c>8700) $stop;
    ok=w.randomize() with { active==local::active; key==1; };
    if (!ok || w.active || w.key!=1) $stop;
    ok=w.randomize() with { active==local::active; key==2; };
    if (ok || w.active || w.key!=1) $stop;
    w.count=1;
    w.count.rand_mode(0);
    ok=w.randomize() with { key==3; };
    if (ok || w.count!=1 || w.key!=1) $stop;
    w.count.rand_mode(1);
    assert(w.randomize && w.randomize);
    $display("ORDERED_OK");
    $finish;
  end
endmodule
