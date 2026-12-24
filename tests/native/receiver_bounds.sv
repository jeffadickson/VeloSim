// QUAL-159. Caller fields never satisfy constraints on a different receiver.
class Sample;
  rand bit [7:0] x;
  rand bit [7:0] y;
  constraint bounds { y inside {[8'd128:8'd200]}; }
endclass
class Owner;
  bit [7:0] x;
  function int draw(Sample s);
    return s.randomize() with { this.x>8'd252; this.x<8'd254; y<8'd129; };
  endfunction
endclass
module t;
  Sample s;
  Owner o;
  int ok;
  initial begin
    s=new;
    o=new;
    o.x=11;
    repeat (32) begin
      s.x=3;
      s.y=4;
      ok=o.draw(s);
      if (ok!=1 || s.x!=253 || s.y!=128 || o.x!=11) $stop;
      // The upper endpoint is inclusive. A failed solve cannot publish x.
      ok=s.randomize() with { this.x==8'd1; this.y>8'd200; };
      if (ok!=0 || s.x!=253 || s.y!=128) $stop;
      ok=s.randomize() with { this.y>=8'd200; };
      if (ok!=1 || s.y!=200) $stop;
    end
    $display("receiver bounds checked");
    $finish;
  end
endmodule
