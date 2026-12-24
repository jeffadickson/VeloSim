// VSIM-M10-QUAL-189. Use non-virtual source declarations on
// both classes. The built-in randomizer must dispatch on the object.
typedef enum int {LOW=4, HIGH=9} Level;
class Base;
  rand bit [7:0] data;
  int trace;
  function void pre_randomize();
    trace=trace*10+2;
  endfunction
  function void post_randomize();
    trace=trace*10+3;
  endfunction
endclass
class Derived extends Base;
  int observed;
  function void pre_randomize();
    trace=1;
    super.pre_randomize();
  endfunction
  function void post_randomize();
    super.post_randomize();
    trace=trace*10+4;
    observed=data;
  endfunction
endclass
class Tagged;
  rand Level level;
endclass
module t;
  initial begin
    automatic Derived child=new;
    automatic Base root=child;
    automatic Tagged tag=new;
    if (!root.randomize() with {data==8'hA_5;}) $stop;
    if (child.observed!=165 || child.trace!=1234) $stop;
    if (!root.randomize() with {data==8'b1111_0010;}) $stop;
    if (child.observed!=242 || child.trace!=1234) $stop;
    if (!child.randomize() with {data==8'o207;}) $stop;
    if (child.observed!=135 || child.trace!=1234) $stop;
    repeat (16) begin
      if (!tag.randomize() with {level==HIGH;}) $stop;
      if (tag.level!=9) $stop;
      if (!tag.randomize() with {level!=HIGH;}) $stop;
      if (tag.level!=4) $stop;
    end
    $display("CALLBACK_OK");
    $finish;
  end
endmodule
