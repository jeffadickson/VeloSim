// VSIM-M10-QUAL-187. Distinguish interleavings, order within
// each source, and the production exit from the enclosing loop.
module t;
  int path;
  int mixed;
  int both;
  int visit;
  int bias;
  initial begin
    repeat (256) begin
      path=0;
      randsequence(main)
        main: rand join (1.0) left right;
        left: {path=path*10+1;} {path=path*10+2;};
        right: {path=path*10+3;} {path=path*10+4;};
      endsequence
      if (!(path inside {1234,3412})) $stop;
      if (path==1234) both++;
      path=0;
      randsequence(main)
        main: rand join (0.0) left right;
        left: {path=path*10+1;} {path=path*10+2;};
        right: {path=path*10+3;} {path=path*10+4;};
      endsequence
      if (!(path inside {1234,3412,1324,1342,3124,3142})) $stop;
      if (!(path inside {1234,3412})) mixed++;
    end
    if (mixed==0 || mixed==256 || both==0 || both==256) $stop;
    bias=1;
    repeat (2) begin
      randsequence(main)
        main: pick done;
        pick: case (bias)
          default: bad;
          1,2: chosen;
          0: skipped;
        endcase;
        chosen: leaf := bias {bias=0;};
        leaf: {visit+=10; if (bias) return; visit+=100;};
        skipped: bad := 0;
        bad: {$stop;};
        done: {visit++;};
      endsequence
    end
    if (visit!=12 || bias!=0) $stop;
    $display("JOIN_OK");
    $finish;
  end
endmodule
