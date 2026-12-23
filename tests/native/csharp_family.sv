// VSIM-M10-QUAL-223. Repeated static types need not imply repeated objects.
class Base;
  rand int value;
endclass
class Link extends Base;
  rand Base child;
endclass
module t;
  initial begin
    automatic Link root=new;
    automatic Link other=new;
    automatic Base tail_obj=new;
    root.child=other;
    other.child=tail_obj;
    tail_obj.value=27;
    tail_obj.value.rand_mode(0);
    if (!root.randomize() || tail_obj.value!=27) $stop;
    tail_obj.value.rand_mode(1);
    repeat (10) if (!root.randomize()) $stop;
    if (tail_obj.value==27 || root.value==0 || other.value==0) $stop;
    $display("FAMILY_OK");
    $finish;
  end
endmodule
