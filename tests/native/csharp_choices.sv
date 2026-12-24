// VSIM-M10-QUAL-186. Check variable weights, explicit empty arms,
// argument capture, default values and isolation across expansions.
module t;
  int hits;
  int total;
  int current;
  int calls;
  function automatic int weight();
    calls++;
    return current;
  endfunction
  function automatic int choose();
    int result;
    result=13;
    randcase
      0: result=20;
      2: result=17;
    endcase
    return result;
  endfunction
  initial begin
    if (choose()!=17) $stop;
    current=0;
    randcase
      weight(): $stop;
      0: $stop;
    endcase
    current=3;
    repeat (32) begin
      randcase
        0: ;
        weight(): hits++;
        current-current: $stop;
      endcase
    end
    if (calls!=33 || hits!=32) $stop;
    randsequence(main)
      main: outer(current) add add(8) repeat (2) add(2);
      void outer(int v): {current=10;} add(v);
      void add(int x=7): {total+=x; hits++;};
    endsequence
    if (current!=10 || total!=22 || hits!=37) $stop;
    $display("CHOICES_OK");
    $finish;
  end
endmodule
