// VSIM-M10-QUAL-184. Require restored values, variation between
// successive samples and independence of the second object.
typedef string Checkpoint;
class Stream;
  rand int value;
  int calls;
  function void mark(); calls++; endfunction
  function void restore_twice();
    string state;
    int first;
    mark;
    state=get_randstate();
    if (!randomize()) $stop;
    first=value;
    if (!randomize()) $stop;
    set_randstate(state);
    if (!randomize() || value!=first) $stop;
  endfunction
endclass
module t;
  initial begin
    automatic Stream a=new;
    automatic Stream b=new;
    automatic Checkpoint state;
    automatic int first;
    automatic int second;
    automatic int other;
    automatic int changed=0;
    a.srandom(17);
    b.srandom(29);
    repeat (32) begin
      state=a.get_randstate();
      if (state=="") $stop;
      if (!a.randomize()) $stop;
      first=a.value;
      if (!a.randomize()) $stop;
      second=a.value;
      if (first!=second) changed++;
      if (!b.randomize()) $stop;
      other=b.value;
      a.set_randstate(state);
      if (!a.randomize() || a.value!=first) $stop;
      if (!a.randomize() || a.value!=second) $stop;
      if (b.value!=other) $stop;
      a.restore_twice();
    end
    if (a.calls!=32 || b.calls!=0) $stop;
    if (changed<2) $stop;
    $display("STATE_OK");
    $finish;
  end
endmodule
