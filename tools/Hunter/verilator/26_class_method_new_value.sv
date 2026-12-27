// A method called at a clock edge sees the value that another block stores at that edge.
// In Verilator 5.050: wrong result, only without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; logic clk=0; logic [7:0] v=0; int bad=0; class C; function logic [7:0] get(); return v; endfunction endclass C c=new; logic [7:0] k=0; always @(posedge clk) v<=v+1; always @(posedge clk) begin if (c.get()!==k) bad++; k<=k+1; end initial begin repeat(5) begin #5 clk=1; #5 clk=0; end `C(bad,0) end endmodule
