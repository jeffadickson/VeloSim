// VSIM-M10-QUAL-240. Exhaust the signed byte domain against integer,
// 64-bit and redundant leading zero indices. Never allocate on a read.
class Memory;
  rand int cells[*];
endclass
module t;
  Memory m;
  int i;
  byte k;
  initial begin
    m=new;
    for (i=0;i<256;i++) begin
      k=i;
      m.cells[k]=i+1;
    end
    if (m.cells.num()!=256) $stop;
    m.cells[64'hffffffffffffffff]=500;
    m.cells[32'hffffffff]=400;
    m.cells[80'h000000000000000000ff]=300;
    if (!m.randomize(null) || m.cells.num()!=258) $stop;
    if (m.cells[8'shff]!=300 || m.cells[-1]!=400 || m.cells[64'hffffffffffffffff]!=500) $stop;
    if (m.cells[257]!=0 || m.cells.num()!=258) $stop;
    for (i=0;i<255;i++) begin
      if (!m.cells.exists(i) || m.cells[i]!=i+1) $stop;
      k=i;
      m.cells.delete(k);
    end
    if (m.cells.num()!=3 || !m.cells.exists(255)) $stop;
    $display("WILDCARD_SWEEP_OK");
    $finish;
  end
endmodule
