// VSIM-M10-QUAL-224. Resolve implication gates from active
// constraints, independent of declaration order and old field values.
class Draw;
  rand bit mode;
  rand bit [1:0] lane;
  rand bit [7:0] x;
  constraint c {
    if (mode) x dist { 8'd5 := 1 };
    else (lane=='0) -> x dist { 8'd12 := 1, 8'd20 := 3 };
  }
  constraint pinned { lane==2'b00; mode==1'b0; }
endclass
class Idle;
  rand bit left,right;
  rand bit [7:0] x;
  constraint c { left -> right -> x dist { 8'd1 := 1 }; }
  constraint d { left==1'b1; right==1'b0; }
endclass
module t;
  Draw d;
  Idle obj;
  int hits;
  initial begin
    d=new;
    d.srandom(332001);
    repeat (4096) begin
      d.mode=1;
      d.lane=2;
      if (!d.randomize() || d.mode || d.lane || !(d.x inside {12,20})) $stop;
      if (d.x==20) hits++;
    end
    if (hits<2850 || hits>3250) $stop;
    obj=new;
    obj.x=4;
    obj.x.rand_mode(0);
    if (!obj.randomize() || obj.x!=4 || !obj.left || obj.right) $stop;
    d.mode.rand_mode(0);
    d.mode=1;
    d.x=9;
    if (d.randomize() || d.x!=9) $stop;
    $display("GUARD_OK");
    $finish;
  end
endmodule
