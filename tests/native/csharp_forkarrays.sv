// Tasks whose forked processes use array arguments, and a call that leaves an argument out.
interface ax(input logic clk);
  task beat(input logic last, input logic [31:0] d, input logic [3:0] s); @(posedge clk) $display("%0t %h %h %b", $time, d, s, last); endtask
  task wr(input logic [31:0] addr, input logic [7:0] len = 0, input logic [31:0] data[], input logic [3:0] strb[] = {}, output int n);
    fork
      begin #1 $display("addr %h", addr); end
      for (int b = 0; b <= len; b++) beat(b == len, data[b], strb.size() > 0 ? strb[b] : 4'hf);
    join
    n = data.size();
  endtask
  task automatic aw(input logic [7:0] len, input logic [31:0] data[], input int q[$], input int fx[3]);
    fork
      for (int b = 0; b <= len; b++) beat(b == len, data[b] + q[b], fx[b]);
    join
  endtask
  task rd(input int n, output logic [31:0] o[]);
    o = new[n];
    fork
      for (int b = 0; b < n; b++) begin @(posedge clk); o[b] = 32'(b * 17); end
    join
  endtask
endinterface
module t; logic clk = 0; always #5 clk = ~clk; ax x(clk); logic [31:0] d[]; int n; int q[$]; int f[3]; logic [3:0] b[]; logic [31:0] e[];
 initial begin e = new[2]; e[0] = 7; e[1] = 8; d = new[3]; foreach (d[i]) d[i] = 32'h100 + i; x.wr(32'h44, 2, d, , n); $display("%0d", n);
  b = new[2]; b[0] = 3; b[1] = 5; x.wr(32'h48, 1, d, b, n);
  q = '{10, 20, 30}; f = '{1, 2, 3}; x.aw(2, d, q, f);
  fork x.aw(0, d, q, f); begin #1 x.aw(1, e, q, f); end join
  x.rd(4, d); $display("%p", d); $display("FORKARRAYS_OK"); $finish; end
endmodule
