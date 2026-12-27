// `process.await()` in a loop over forked processes never returns (without -O0) or stops with a null pointer (with it).
// In Verilator 5.050: crash, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; int n=0; initial begin process p[3]; for(int i=0;i<3;i++) begin automatic int k=i; fork begin p[k]=process::self(); #(k+1) n++; end join_none end #0; for(int i=0;i<3;i++) p[i].await(); `C(n,3) $finish; end initial #100 begin `C(n,99) $finish; end endmodule
