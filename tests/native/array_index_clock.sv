// VSIM-M10-QUAL-032. Exercise reductions through clocked input ports.
module t(input bit clk, input int k, input int v,
         output int qsum, output int msum);
  int q[$], m[int];
  always @(posedge clk) begin
    q.push_back(v);
    m[k]=v;
    qsum=q.sum() with (item * item.index);
    msum=m.sum() with (item.index * item);
  end
endmodule
