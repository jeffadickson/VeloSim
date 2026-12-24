// VSIM-M10-QUAL-225. Return leaves the current production.
// Break must also escape its caller, an enclosing repeat and a tail loop.
module t;
  int visits;
  int resumed;
  initial begin
    randsequence(start)
      start: repeat(3) early finish_up;
      early: { visits++; return; visits+=1000; };
      finish_up: { resumed++; };
    endsequence
    if (visits!=3 || resumed!=1) $stop;
    visits=0;
    randsequence(start)
      start: repeat(4) outer finish_up;
      outer: inner finish_up;
      inner: { visits++; if (visits==2) break; };
      finish_up: { resumed++; };
    endsequence
    if (visits!=2 || resumed!=2) $stop;
    visits=0;
    randsequence(start)
      start: again finish_up;
      again: { visits++; if (visits==10000) break; } again;
      finish_up: { resumed++; };
    endsequence
    if (visits!=10000 || resumed!=2) $stop;
    $display("TAIL_OK");
    $finish;
  end
endmodule
