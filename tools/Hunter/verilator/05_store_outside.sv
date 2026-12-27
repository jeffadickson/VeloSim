// A store to an index outside of a vector or array changes another bit or element.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; logic [7:0] v=0; logic [7:0] m[5]; logic [4:0][3:0] p='0; int i; initial begin foreach(m[k]) m[k]=0; #1 i=9; v[i]=1; `C(v,8'h0) i=-3; v[i]=1; `C(v,8'h0) i=6; m[i]=8'h55; `C(m[0]|m[1]|m[2]|m[3]|m[4],8'h0) i=5; p[i]=4'hf; `C(p,20'h0) i=6; p[i]=4'hf; `C(p,20'h0) i=6; v[i+:4]=4'hf; `C(v,8'hc0) end endmodule
