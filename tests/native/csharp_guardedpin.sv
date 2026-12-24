// VSIM-M10-QUAL-212. One selector partition has eight legal
// completions. The other has one. Both share the same target.
class G;
  int state;
  rand bit [2:0] value;
  rand bit select_pin;
  constraint guard { if (select_pin) { ((state==0) ? value==3 : 1'b1); } }
endclass
module t;
  int pending[$];
  class Reader;
    rand bit dequeue;
    constraint safe { if (pending.size()==0) { dequeue==0; } }
  endclass
  G obj;
  Reader reader;
  int hits[9];
  int reads;
  initial begin
    obj=new;
    obj.srandom(313001);
    repeat (9216) begin
      if (!obj.randomize()) $stop;
      if (obj.select_pin && obj.value!=3) $stop;
      if (obj.select_pin) hits[8]++;
      else hits[obj.value]++;
    end
    for (int i=0; i<9; i++) if (hits[i]<800 || hits[i]>1250) $stop;
    obj.value=5;
    obj.value.rand_mode(0);
    obj.select_pin=1;
    obj.select_pin.rand_mode(0);
    if (obj.randomize() || obj.value!=5 || !obj.select_pin) $stop;
    obj.state=1;
    if (!obj.randomize() || obj.value!=5 || !obj.select_pin) $stop;
    obj.state=0;
    obj.select_pin.rand_mode(1);
    if (!obj.randomize() || obj.select_pin || obj.value!=5) $stop;
    reader=new;
    reader.srandom(313002);
    if (!reader.randomize() || reader.dequeue) $stop;
    pending.push_back(42);
    repeat (128) begin
      if (!reader.randomize()) $stop;
      if (reader.dequeue) reads++;
    end
    if (reads<30 || reads>98) $stop;
    pending.delete();
    reader.dequeue=1;
    reader.dequeue.rand_mode(0);
    if (reader.randomize() || !reader.dequeue) $stop;
    $display("GUARDED_PIN_OK");
    $finish;
  end
endmodule
