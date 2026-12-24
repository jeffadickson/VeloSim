// VSIM-M10-QUAL-222. Exercise two complete 17-bit permutations,
// crossing the old materialization limit, plus a 32-bit prefix.
class Draw #(parameter int W);
  randc bit [W-1:0] value;
  function int next_value;
    if (!randomize()) $stop;
    return value;
  endfunction
endclass
module t;
  Draw #(17) small_draw;
  Draw #(.W(32)) large_draw;
  bit seen[131072];
  int v;
  int top;
  initial begin
    small_draw=new;
    large_draw=new;
    repeat (2) begin
      for (int i=0;i<131072;++i) seen[i]=0;
      for (int i=0;i<131072;++i) begin
        v=small_draw.next_value();
        if (v<0 || v>=131072 || seen[v]) $stop;
        seen[v]=1;
      end
      for (int i=0;i<131072;++i) if (!seen[i]) $stop;
    end
    repeat (4096) begin
      v=large_draw.next_value();
      if (v<0) top++;
    end
    if (top<1800 || top>2300) $stop;
    $display("WIDE_CYCLE_OK");
    $finish;
  end
endmodule
