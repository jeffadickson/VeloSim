// VSIM-M10-QUAL-040. Snapshot a fixed return on each rising edge.
module t(input bit clk, input int idx, input int payload,
         output int x0, output int x1, output int x2, output int x3);
  typedef int row_t[4];
  function automatic row_t make(input int key, input int v);
    static int calls = 0;
    row_t tmp;
    ++calls;
    tmp[key] = v + calls;
    return tmp;
  endfunction
  always @(posedge clk) begin
    automatic row_t row = make(idx, payload);
    x0 = row[0];
    x1 = row[1];
    x2 = row[2];
    x3 = row[3];
  end
endmodule
