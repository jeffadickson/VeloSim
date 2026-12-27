// `{p.x, p.y} = {p.y, p.x}` on variables of an interface gives both the same value.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
interface b; logic [3:0] x=3,y=9; endinterface
module t; b p(); initial begin #1 {p.x,p.y}={p.y,p.x}; `C(p.x,4'd9) `C(p.y,4'd3) end endmodule
